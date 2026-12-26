// medulla/menu.hpp - the context menu, and a parameter as a slider in it
// Rack side: included once, by src/medulla.cpp.

#pragma once

// A parameter as a slider in the context menu.
struct MedullaSlider : ui::Slider {
    explicit MedullaSlider(Quantity* q) {
        quantity = q;
        box.size.x = 220.f;
    }
};

namespace medulla {

inline std::string chooseFile(osdialog_file_action action, const std::string& dir, const char* name,
                              const char* filters) {
    osdialog_filters* f = osdialog_filters_parse(filters);
    char* p = osdialog_file(action, dir.empty() ? NULL : dir.c_str(), name, f);
    osdialog_filters_free(f);
    if (!p) return "";
    std::string s(p);
    std::free(p);
    return s;
}

inline void appendMedullaMenu(Menu* menu, Medulla* m) {
    std::string dir, base;
    {
        std::lock_guard<std::mutex> lk(m->infoMutex);
        dir = system::getDirectory(m->filePath);
        base = system::getStem(m->filePath);
    }
    if (base.empty()) base = "medulla";

    menu->addChild(new MenuSeparator);
    menu->addChild(createMenuItem("Load audio...", "", [=]() {
        std::string p = chooseFile(OSDIALOG_OPEN, dir, NULL, "Audio:wav,flac,mp3");
        if (!p.empty()) m->requestLoad(p);
    }));
    menu->addChild(createMenuItem("Save buffer as...", "", [=]() {
        std::string p = chooseFile(OSDIALOG_SAVE, dir, (base + ".wav").c_str(), "WAV:wav");
        if (p.empty()) return;
        if (system::getExtension(p).empty()) p += ".wav";
        Job j;
        j.kind = Job::SAVE;
        j.path = p;
        m->pushJob(j);
    }));
    menu->addChild(createMenuItem("Export stems...", "", [=]() {
        std::string p = chooseFile(OSDIALOG_SAVE, dir, (base + ".wav").c_str(), "WAV:wav");
        if (p.empty()) return;
        Job j;
        j.kind = Job::EXPORT_STEMS;
        j.path = p;
        m->pushJob(j);
    }));
    menu->addChild(createMenuItem("Export stretched render...", "", [=]() {
        std::string p = chooseFile(OSDIALOG_SAVE, dir, (base + ".wav").c_str(), "WAV:wav");
        if (p.empty()) return;
        Job j;
        j.kind = Job::EXPORT_RENDER;
        j.path = p;
        j.ctl = m->knobControls(j.level);
        j.stems = m->renderStems;
        m->pushJob(j);
    }));
    menu->addChild(createBoolPtrMenuItem("Include stretched stems", "", &m->renderStems));
    menu->addChild(createMenuItem("Clear buffer", "", [=]() { m->requestClearFromUi(); }));

    menu->addChild(new MenuSeparator);
    menu->addChild(createIndexSubmenuItem("Max length", {"15 s", "30 s", "45 s", "60 s"},
        [=]() { return m->maxSeconds / 15 - 1; },
        [=](int i) { m->maxSeconds = 15 * (i + 1); }));
    menu->addChild(createIndexSubmenuItem("REC input", {"Gate", "Toggle"},
        [=]() { return m->recMode; },
        [=](int i) { m->recMode = i; }));
    menu->addChild(createIndexSubmenuItem("Normalize", {"Off", "On"},
        [=]() { return m->normalize ? 1 : 0; },
        [=](int i) { m->normalize = i == 1; }));

    menu->addChild(new MenuSeparator);
    menu->addChild(createSubmenuItem("Analysis", "", [=](Menu* sub) {
        // the separation's knobs: each move analyses the buffer again
        for (int id : { Medulla::HLEN_PARAM, Medulla::PLEN_PARAM, Medulla::BIAS_PARAM })
            sub->addChild(new MedullaSlider(m->paramQuantities[id]));
        sub->addChild(createBoolMenuItem("Freeze slices", "",
            [=]() { return m->freezeSlices.load(); },
            [=](bool on) {
                m->freezeSlices.store(on);
                // let go: the cuts follow the knobs again
                if (!on && m->hasMaterial.load()) m->reqOnsets.store(true);
            }));
        sub->addChild(createIndexSubmenuItem("FFT size", {"2048", "4096", "8192"},
            [=]() { return m->fftSizeAnalysis == 2048 ? 0 : m->fftSizeAnalysis == 8192 ? 2 : 1; },
            [=](int i) { m->fftSizeAnalysis = 2048 << i; }));
        sub->addChild(createIndexSubmenuItem("Stereo mask", {"Linked (mid)", "Independent"},
            [=]() { return m->stereoMaskLinked ? 0 : 1; },
            [=](int i) { m->stereoMaskLinked = i == 0; }));
    }));
    menu->addChild(createSubmenuItem("Stretch engine", "", [=](Menu* sub) {
        sub->addChild(createIndexSubmenuItem("PV window", {"2048", "4096", "8192"},
            [=]() { return m->pvSize == 2048 ? 0 : m->pvSize == 8192 ? 2 : 1; },
            [=](int i) { m->pvSize = 2048 << i; }));
        sub->addChild(createIndexSubmenuItem("PV phase", {"Standard", "Phase locked", "Random"},
            [=]() { return m->pvPhase; },
            [=](int i) { m->pvPhase = i; }));
        sub->addChild(createIndexSubmenuItem("Stereo phase", {"Linked", "Independent"},
            [=]() { return m->stereoPhaseLinked ? 0 : 1; },
            [=](int i) { m->stereoPhaseLinked = i == 0; }));
        sub->addChild(createIndexSubmenuItem("OLA window", {"256", "512", "1024"},
            [=]() { return m->olaSize == 256 ? 0 : m->olaSize == 1024 ? 2 : 1; },
            [=](int i) { m->olaSize = 256 << i; }));
        sub->addChild(createIndexSubmenuItem("OLA jitter", {"Off", "Low", "High"},
            [=]() { return m->olaJitter; },
            [=](int i) { m->olaJitter = i; }));
        sub->addChild(createIndexSubmenuItem("OLA reverse grains", {"On", "Off"},
            [=]() { return m->olaReverseGrains ? 0 : 1; },
            [=](int i) { m->olaReverseGrains = i == 0; }));
        sub->addChild(createIndexSubmenuItem("Pitch quantize", {"Off", "Semitones"},
            [=]() { return m->pitchQuantize ? 1 : 0; },
            [=](int i) { m->pitchQuantize = i == 1; }));
    }));
    menu->addChild(createSubmenuItem("Playback", "", [=](Menu* sub) {
        sub->addChild(createIndexSubmenuItem("One-shot end", {"Silence", "Hold"},
            [=]() { return m->oneShotHold ? 1 : 0; },
            [=](int i) { m->oneShotHold = i == 1; }));
        sub->addChild(createSubmenuItem("Retrigger (BEAT)", "", [=](Menu* r) {
            r->addChild(createIndexSubmenuItem("Mode", {"Choke (a new start cuts what plays)", "Overlap (what plays rings on, 4 voices)"},
                [=]() { return m->retrigOverlap ? 1 : 0; },
                [=](int i) { m->retrigOverlap = i == 1; }));
            r->addChild(createIndexSubmenuItem("Voices full", {"Steal the oldest", "Ignore the new trigger"},
                [=]() { return m->retrigIgnore ? 1 : 0; },
                [=](int i) { m->retrigIgnore = i == 1; }));
            r->addChild(createIndexSubmenuItem("Overlap end", {"At the slot's end (at this stretch)", "When its tail ends (its own length)"},
                [=]() { return m->overlapTail ? 1 : 0; },
                [=](int i) { m->overlapTail = i == 1; }));
        }));
        sub->addChild(createIndexSubmenuItem("Change of slot (BEAT)", {"At once", "At the slice's end", "At the region's end",
                "On the next beat (without a clock, the slice's end)"},
            [=]() { return m->slotChange; },
            [=](int i) { m->slotChange = i; }));
        sub->addChild(createIndexSubmenuItem("POS output (FREE)", {"With the sound", "With the head (ahead of the sound)"},
            [=]() { return m->posAhead ? 1 : 0; },
            [=](int i) { m->posAhead = i == 1; }));
        sub->addChild(createIndexSubmenuItem("TRIG input behaviour", {"Trigger", "Gate (one-shot plays while held)"},
            [=]() { return m->trigGate ? 1 : 0; },
            [=](int i) { m->trigGate = i == 1; }));
        sub->addChild(createIndexSubmenuItem("START / LEN input, snapped", {"0..10 V across the slots", "1/12 V per slot"},
            [=]() { return m->slotSelect; },
            [=](int i) { m->slotSelect = i; }));
    }));
    menu->addChild(createSubmenuItem("Clock", "", [=](Menu* sub) {
        static const int ppqn[4] = { 1, 2, 4, 24 };
        sub->addChild(createIndexSubmenuItem("Pulses per beat", {"1", "2", "4", "24"},
            [=]() { for (int i = 0; i < 4; ++i) if (m->clockPpqn == ppqn[i]) return i; return 0; },
            [=](int i) { m->clockPpqn = ppqn[i]; }));
        sub->addChild(createIndexSubmenuItem("Loop beats", {"Auto (from the tempo found)", "1", "2", "4", "8", "16", "32"},
            [=]() { return m->loopBeats <= 0 ? 0 : 1 + (int)std::lround(std::log2((double)m->loopBeats)); },
            [=](int i) { m->loopBeats = i == 0 ? 0 : 1 << (i - 1); }));
    }));
}

} // namespace medulla
