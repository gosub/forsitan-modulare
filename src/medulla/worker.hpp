// medulla/worker.hpp - the worker thread's side of the module: requests, analysis, load, save, export
// Rack side: included once, by src/medulla.cpp.

#pragma once

inline void Medulla::pushJob(const Job& j) {
    {
        std::lock_guard<std::mutex> lk(jobMutex);
        jobs.push_back(j);
    }
    jobCv.notify_all();
}

// LOAD from the UI thread; ignored while recording (doc/design 4)
inline void Medulla::requestLoad(const std::string& path, bool fromPatch) {
    if (isRecording.load()) return;
    cancel.store(true);
    Job j;
    j.kind = Job::LOAD;
    j.path = path;
    j.fromPatch = fromPatch;
    pushJob(j);
}

inline void Medulla::requestClearFromUi() {
    cancel.store(true);
    reqClear.store(true);
    jobCv.notify_all();
}

inline void Medulla::sweepRetired() {
    for (int i = 0; i < 4; ++i) {
        Analysis* r = retired[i].exchange(nullptr);
        if (r) {
            if (r == lastPublished) lastPublished = nullptr;
            delete r;
        }
    }
}

inline void Medulla::publish(Analysis* a) {
    sweepRetired();
    Analysis* prev = incoming.exchange(a);
    if (prev) {
        // never reached the audio thread
        if (prev == lastPublished) lastPublished = nullptr;
        delete prev;
    }
    lastPublished = a;
    hasMaterial.store(a && a->mat.length > 0);
}

inline HpssParams Medulla::analysisParams() {
    HpssParams p;
    p.fftSize = fftSizeAnalysis;
    p.hLenMs = 50.f * std::pow(20.f, params[HLEN_PARAM].getValue());
    p.pLenHz = 100.f * std::pow(40.f, params[PLEN_PARAM].getValue());
    p.bias = params[BIAS_PARAM].getValue();
    p.linked = stereoMaskLinked;
    return p;
}

inline OnsetParams Medulla::onsetParams() {
    OnsetParams o;
    o.sens = params[SENS_PARAM].getValue();
    o.hitMaxMs = 10.f * std::pow(20.f, params[BODY_PARAM].getValue());
    o.holdMs = 10.f * std::pow(50.f, params[HOLD_PARAM].getValue());
    o.slice = params[SLICE_PARAM].getValue() > 0.5f ? SLICE_GRID : SLICE_ONSETS;
    o.gridDiv = 0.25 * std::exp2(clamp(std::round(params[GRID_PARAM].getValue()), 0.f, 5.f));
    o.quant = params[QUANT_PARAM].getValue();
    return o;
}

// the hits of an analysis, from the mid of its original and of its P
inline void Medulla::findAttacks(Analysis& a) {
    const Original& o = *a.orig;
    long n = o.length();
    std::vector<float> mid(n), pm(n);
    for (long i = 0; i < n; ++i) {
        mid[i] = o.channels > 1 ? 0.5f * (o.ch[0][i] + o.ch[1][i]) : o.ch[0][i];
        pm[i] = o.channels > 1 ? 0.5f * (a.comps->p[0][i] + a.comps->p[1][i]) : a.comps->p[0][i];
    }
    a.hits = findHits(mid, pm, o.sampleRate, onsetParams());
}

inline void Medulla::makeOverview(const Analysis& a) {
    Overview o;
    const Original& src = *a.orig;
    long n = src.length();
    int cols = kOverviewColumns;
    o.columns = cols;
    o.lo.assign(cols, 0.f);
    o.hi.assign(cols, 0.f);
    o.h.assign(cols, 0.f);
    o.p.assign(cols, 0.f);
    for (int x = 0; x < cols && n > 0; ++x) {
        long i0 = (long)((double)x / cols * n), i1 = std::max(i0 + 1, (long)((double)(x + 1) / cols * n));
        float lo = 0.f, hi = 0.f, hp = 0.f, pp = 0.f;
        for (long i = i0; i < i1 && i < n; ++i) {
            for (int c = 0; c < src.channels; ++c) {
                float v = src.ch[c][i];
                lo = std::min(lo, v);
                hi = std::max(hi, v);
                hp = std::max(hp, std::fabs(a.comps->h[c][i]));
                pp = std::max(pp, std::fabs(a.comps->p[c][i]));
            }
        }
        o.lo[x] = lo;
        o.hi[x] = hi;
        o.h[x] = hp;
        o.p[x] = pp;
    }
    for (long on : a.hits.onset) o.hits.push_back(n > 0 ? (float)on / n : 0.f);
    // the slots, as the engine cuts the whole buffer (BeatView): a first
    // one before the first attack, unless that is at the start
    if (a.hits.onset.empty() || a.hits.onset[0] > 0) o.starts.push_back(0.f);
    o.starts.insert(o.starts.end(), o.hits.begin(), o.hits.end());
    std::lock_guard<std::mutex> lk(infoMutex);
    overview.lo.swap(o.lo);
    overview.hi.swap(o.hi);
    overview.h.swap(o.h);
    overview.p.swap(o.p);
    overview.hits.swap(o.hits);
    overview.starts.swap(o.starts);
    overview.bpm = a.hits.bpm;
    overview.beats = a.hits.beats;
    overview.columns = o.columns;
    overviewVersion++;
}

inline void Medulla::clearOverview() {
    std::lock_guard<std::mutex> lk(infoMutex);
    overview = Overview();
    overviewVersion++;
}

// Analyse `current` and publish it. false if cancelled or failed.
inline bool Medulla::analyseCurrent() {
    if (!current || current->length() == 0) return false;
    workerState.store(WS_ANALYZING);
    progress.store(0.f);
    // a sample rate change since the buffer was made: resample first
    float rate = engineRate.load();
    if ((int)current->sampleRate != (int)rate) {
        std::shared_ptr<Original> o = std::make_shared<Original>(*current);
        resampleTo(*o, rate);
        current = o;
    }
    cancel.store(false);
    std::unique_ptr<Analysis> a(new Analysis());
    a->orig = current;
    std::shared_ptr<Components> comps = std::make_shared<Components>();
    HpssParams prm = analysisParams();
    const float* in[2] = { current->ch[0].data(), current->channels > 1 ? current->ch[1].data() : nullptr };
    bool ok = hpss(in, current->channels, (size_t)current->length(), current->sampleRate, prm,
                   comps->h, comps->p, &cancel, &progress);
    if (ok) {
        a->comps = comps;
        // frozen slices outlive a new separation of the same buffer, not a
        // new buffer
        Analysis* last = lastPublished;
        if (freezeSlices.load() && last && last->orig == current) a->hits = last->hits;
        else findAttacks(*a);
    }
    workerState.store(WS_IDLE);
    if (!ok) return false;
    a->view();
    makeOverview(*a);
    publish(a.release());
    return true;
}

// SENS or HIT moved: the same components, new hits.
inline void Medulla::redoAttacks() {
    Analysis* last = lastPublished;
    if (!last || !last->orig || !last->comps) return;
    std::unique_ptr<Analysis> a(new Analysis());
    a->orig = last->orig;
    a->comps = last->comps;
    findAttacks(*a);
    a->view();
    makeOverview(*a);
    publish(a.release());
}

// A new buffer from a recording or a file: checks, normalise, analyse.
inline bool Medulla::adopt(std::shared_ptr<Original> o, const std::string& path, bool fromRecording) {
    if (o->length() < kMinLength) {
        std::lock_guard<std::mutex> lk(infoMutex);
        tooShort = true;
        return false;
    }
    if (normalize) {
        float peak = 0.f;
        for (int c = 0; c < o->channels; ++c)
            for (float v : o->ch[c]) peak = std::max(peak, std::fabs(v));
        if (peak > 1e-6f) {
            float g = kVolts / peak;
            for (int c = 0; c < o->channels; ++c)
                for (float& v : o->ch[c]) v *= g;
        }
    }
    current = o;
    {
        std::lock_guard<std::mutex> lk(infoMutex);
        filePath = path;
        unsaved = fromRecording;
        fileMissing = false;
        tooShort = false;
        loadFailed = false;
    }
    return analyseCurrent();
}

inline void Medulla::doClear() {
    current.reset();
    std::unique_ptr<Analysis> empty(new Analysis());
    publish(empty.release());
    clearOverview();
    std::lock_guard<std::mutex> lk(infoMutex);
    filePath.clear();
    unsaved = false;
    fileMissing = false;
    tooShort = false;
    loadFailed = false;
}

inline void Medulla::doLoad(const Job& j) {
    if (j.fromPatch && !system::exists(j.path)) {
        current.reset();
        std::unique_ptr<Analysis> empty(new Analysis());
        publish(empty.release());
        clearOverview();
        std::lock_guard<std::mutex> lk(infoMutex);
        filePath = j.path;   // kept until CLEAR or a new load
        fileMissing = true;
        unsaved = false;
        return;
    }
    workerState.store(WS_LOADING);
    std::shared_ptr<Original> o = std::make_shared<Original>();
    bool truncated = false;
    bool ok = decodeFile(j.path, *o, (float)maxSeconds, truncated);
    if (ok) {
        for (int c = 0; c < o->channels; ++c)
            for (float& v : o->ch[c]) v *= kVolts;
        resampleTo(*o, engineRate.load());
    }
    workerState.store(WS_IDLE);
    if (!ok) {
        std::lock_guard<std::mutex> lk(infoMutex);
        loadFailed = true;
        return;
    }
    if (truncated) {
        std::lock_guard<std::mutex> lk(infoMutex);
        truncatedUntil = system::getTime() + kTruncatedShow;
    }
    adopt(o, j.path, false);
}

inline void Medulla::doSave(const Job& j) {
    if (!current) return;
    if (!writeWav(j.path, current->channels, current->sampleRate, current->ch, current->length())) {
        WARN("medulla: cannot write %s", j.path.c_str());
        return;
    }
    std::lock_guard<std::mutex> lk(infoMutex);
    filePath = j.path;
    unsaved = false;
    fileMissing = false;
}

inline std::string Medulla::stemBase(const std::string& path) {
    std::string ext = system::getExtension(path);
    return ext.empty() ? path : path.substr(0, path.size() - ext.size());
}

inline void Medulla::doExportStems(const Job& j) {
    Analysis* a = lastPublished;
    if (!a || !a->orig || !a->comps) return;
    std::string base = stemBase(j.path);
    long n = a->mat.length;
    int ch = a->orig->channels;
    float rate = a->orig->sampleRate;
    writeWav(base + "_H.wav", ch, rate, a->comps->h, n);
    writeWav(base + "_P.wav", ch, rate, a->comps->p, n);
}

// One full pass of the H head over the loop, offline, at the knob values.
inline void Medulla::doExportRender(const Job& j) {
    Analysis* a = lastPublished;
    if (!a || !a->orig || a->mat.length <= 0) return;
    std::string base = stemBase(j.path);
    float rate = a->orig->sampleRate;
    int ch = a->orig->channels;
    std::unique_ptr<medulla::Engine> e(new medulla::Engine());
    e->setSampleRate(rate);
    Controls c = j.ctl;
    c.freeze = false;   // a frozen pass never ends
    c.scrub = false;
    c.trig = true;
    c.gateMode = false;
    e->setMaterial(&a->mat, c);
    e->region(c);
    long latency = c.pvSize / 2;
    long total = (long)std::ceil((e->regE - e->regS) * std::max(1.f / 16.f, c.alpha));
    WavWriter mix, stems[COMP_COUNT];
    if (!mix.begin(base + "_render.wav", ch, rate)) return;
    const char* names[COMP_COUNT] = { "_H_stretched.wav", "_P_stretched.wav" };
    if (j.stems)
        for (int k = 0; k < COMP_COUNT; ++k)
            stems[k].begin(base + names[k], ch, rate);
    const long block = 4096;
    std::vector<float> buf[1 + COMP_COUNT][2];
    for (auto& b : buf) for (auto& v : b) v.resize(block);
    long done = -latency;
    cancel.store(false);
    while (done < total && !cancel.load()) {
        long n = 0;
        while (n < block && done < total) {
            Out o = e->process(c);
            c.trig = false;
            if (done >= 0) {
                for (int cc = 0; cc < 2; ++cc) {
                    float m = 0.f;
                    for (int k = 0; k < COMP_COUNT; ++k) {
                        buf[1 + k][cc][n] = o.comp[k][cc];
                        m += j.level[k] * o.comp[k][cc];
                    }
                    buf[0][cc][n] = m;
                }
                n++;
            }
            done++;
        }
        const float* d[2] = { buf[0][0].data(), buf[0][1].data() };
        mix.write(d, n);
        for (int k = 0; k < COMP_COUNT; ++k) {
            if (!stems[k].open) continue;
            const float* s[2] = { buf[1 + k][0].data(), buf[1 + k][1].data() };
            stems[k].write(s, n);
        }
        progress.store((float)std::max(0L, done) / std::max(1L, total));
    }
}

inline void Medulla::finishRecording(RecBuffer* rb) {
    std::unique_ptr<RecBuffer> hold(rb);
    if (rb->written <= 0) return;
    std::shared_ptr<Original> o = std::make_shared<Original>();
    o->channels = rb->channels;
    o->sampleRate = rb->sampleRate;
    for (int c = 0; c < rb->channels; ++c) {
        o->ch[c].assign(rb->ch[c].begin(), rb->ch[c].begin() + rb->written);
    }
    hold.reset();   // the 60 s buffer goes before the analysis needs memory
    adopt(o, "", true);
}

inline void Medulla::workerLoop() {
    while (true) {
        {
            std::unique_lock<std::mutex> lk(jobMutex);
            jobCv.wait_for(lk, std::chrono::milliseconds(20),
                           [&]() { return stopping || !jobs.empty(); });
            if (stopping) break;
        }
        sweepRetired();
        try {
            if (reqRecord.exchange(false)) {
                std::unique_ptr<RecBuffer> rb(new RecBuffer());
                rb->channels = reqRecChannels.load();
                rb->sampleRate = engineRate.load();
                rb->capacity = (long)(maxSeconds * rb->sampleRate);
                for (int c = 0; c < rb->channels; ++c) rb->ch[c].assign(rb->capacity, 0.f);
                delete recReady.exchange(rb.release());
                continue;
            }
            if (RecBuffer* rb = recDone.exchange(nullptr)) {
                finishRecording(rb);
                continue;
            }
            if (reqClear.exchange(false)) {
                doClear();
                continue;
            }
            Job j;
            bool have = false;
            {
                std::lock_guard<std::mutex> lk(jobMutex);
                if (!jobs.empty()) {
                    j = jobs.front();
                    jobs.pop_front();
                    have = true;
                }
            }
            if (have) {
                switch (j.kind) {
                    case Job::LOAD: doLoad(j); break;
                    case Job::SAVE: doSave(j); break;
                    case Job::EXPORT_STEMS: doExportStems(j); break;
                    case Job::EXPORT_RENDER: doExportRender(j); break;
                }
                continue;
            }
            if (reqResample.exchange(false) | reqAnalyze.exchange(false)) {
                reqOnsets.store(false);   // a new analysis finds its own hits
                analyseCurrent();
                continue;
            }
            if (reqOnsets.exchange(false)) {
                redoAttacks();
                continue;
            }
        }
        catch (const std::bad_alloc&) {
            workerState.store(WS_IDLE);
            WARN("medulla: out of memory");
            std::lock_guard<std::mutex> lk(infoMutex);
            loadFailed = true;
        }
        catch (...) {
            workerState.store(WS_IDLE);
            WARN("medulla: worker job failed");
        }
    }
}
