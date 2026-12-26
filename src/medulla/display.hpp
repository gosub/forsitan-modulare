// medulla/display.hpp - the display: the buffer, H and P, the hits, the region and the head; a click picks a slot as the region, a drag a span
// Rack side: included once, by src/medulla.cpp.

#pragma once

// ==================================================================== display

struct MedullaDisplay : TransparentWidget {
    Medulla* module = nullptr;
    Overview ov;
    int seen = -1;

    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) {
            TransparentWidget::drawLayer(args, layer);
            return;
        }
        NVGcontext* vg = args.vg;
        const float W = box.size.x, H = box.size.y;
        const float textH = 9.f;
        const float waveTop = 2.f, waveH = H - textH - 4.f;
        const NVGcolor yellow = nvgRGB(0xff, 0xd5, 0x00);
        const NVGcolor colH = nvgRGB(0xff, 0xd5, 0x00);
        const NVGcolor colP = nvgRGB(0x4f, 0xc3, 0xf7);
        const NVGcolor colWarn = nvgRGB(0xe0, 0x70, 0x50);
        const NVGcolor grey = nvgRGB(0x80, 0x80, 0x80);

        std::shared_ptr<window::Font> font = APP->window->loadFont(asset::system("res/fonts/ShareTechMono-Regular.ttf"));

        std::string status, name, flags;
        if (!module) {
            status = "medulla";
        }
        else {
            {
                std::lock_guard<std::mutex> lk(module->infoMutex);
                if (module->overviewVersion != seen) {
                    ov = module->overview;
                    seen = module->overviewVersion;
                }
                name = system::getFilename(module->filePath);
                if (module->unsaved) flags += " UNSAVED";
                if (system::getTime() < module->truncatedUntil) flags += " TRUNCATED";
                if (module->fileMissing) flags += " FILE MISSING";
                if (module->tooShort) flags += " TOO SHORT";
                if (module->loadFailed) flags += " LOAD FAILED";
            }
            int ws = module->workerState.load();
            if (module->isRecording.load())
                status = string::f("REC %.1f s", module->recSeconds.load());
            else if (ws == WS_LOADING)
                status = "LOADING";
            else if (ws == WS_ANALYZING)
                status = string::f("ANALYZING %d%%", (int)(100.f * module->progress.load()));
            else if (module->hasMaterial.load())
                status = "READY";
            else
                status = "EMPTY";
            if (module->params[Medulla::MODE_PARAM].getValue() > 0.5f) status += "  BEAT";
            if (module->freezeSlices.load() && module->hasMaterial.load()) status += "  SLICES FROZEN";
            int si = module->slotFirst.load(), sn = module->slotSpan.load();
            if (si > 0 && module->hasMaterial.load()) {
                if (sn <= 1) status += string::f("  SLOT %d/%d", si, module->slotTotal.load());
                else status += string::f("  SLOTS %d-%d/%d", si, si + sn - 1, module->slotTotal.load());
            }
            if (ov.bpm > 0. && module->hasMaterial.load())
                status += string::f("  %.1f bpm, %d beats", ov.bpm, ov.beats);
        }

        // the buffer: original extent in grey, H and P peaks over it
        bool wave = module && ov.columns > 0 && module->hasMaterial.load();
        float mid = waveTop + waveH * 0.5f, half = waveH * 0.5f;
        if (wave) {
            float scale = 0.f;
            for (int x = 0; x < ov.columns; ++x) scale = std::max(scale, std::max(-ov.lo[x], ov.hi[x]));
            scale = scale > 1e-6f ? half / scale : 0.f;
            float colW = W / ov.columns;

            // the region, brighter snapped to the slots
            float la = module->loopA.load() * W, lb = module->loopB.load() * W;
            bool slot = module->slotFirst.load() > 0;
            nvgBeginPath(vg);
            nvgRect(vg, la, waveTop, std::max(1.f, lb - la), waveH);
            nvgFillColor(vg, nvgRGBA(0xff, 0xd5, 0x00, slot ? 0x30 : 0x18));
            nvgFill(vg);
            // slots picked and waiting for their moment: an outline
            float wa = module->waitA.load() * W, wb = module->waitB.load() * W;
            if (wa >= 0.f && wb > wa) {
                nvgBeginPath(vg);
                nvgRect(vg, wa + 0.5f, waveTop + 0.5f, std::max(1.f, wb - wa - 1.f), waveH - 1.f);
                nvgStrokeColor(vg, yellow);
                nvgStrokeWidth(vg, 1.f);
                nvgStroke(vg);
            }

            nvgBeginPath(vg);
            for (int x = 0; x < ov.columns; ++x)
                nvgRect(vg, x * colW, mid - ov.hi[x] * scale, colW, std::max(0.5f, (ov.hi[x] - ov.lo[x]) * scale));
            nvgFillColor(vg, nvgRGBA(0x80, 0x80, 0x80, 0x90));
            nvgFill(vg);
            // H above the line, P below, as envelopes
            const NVGcolor cols[2] = { colH, colP };
            const std::vector<float>* env[2] = { &ov.h, &ov.p };
            for (int j = 0; j < 2; ++j) {
                nvgBeginPath(vg);
                for (int x = 0; x < ov.columns; ++x) {
                    float y = mid + (j == 0 ? -1.f : 1.f) * (*env[j])[x] * scale;
                    if (x == 0) nvgMoveTo(vg, 0.f, y);
                    else nvgLineTo(vg, (x + 0.5f) * colW, y);
                }
                nvgStrokeColor(vg, cols[j]);
                nvgStrokeWidth(vg, 0.8f);
                nvgStroke(vg);
            }
            // the attacks: a tick each along the bottom, bright in BEAT
            bool beatMode = module->params[Medulla::MODE_PARAM].getValue() > 0.5f;
            nvgBeginPath(vg);
            for (float hf : ov.hits) {
                float x = hf * W;
                nvgMoveTo(vg, x, waveTop + waveH);
                nvgLineTo(vg, x, waveTop + waveH - 4.f);
            }
            nvgStrokeColor(vg, beatMode ? nvgRGB(0xf9, 0xf9, 0xf9) : nvgRGBA(0xf9, 0xf9, 0xf9, 0x50));
            nvgStrokeWidth(vg, 0.6f);
            nvgStroke(vg);
            // the head, with an arrow for its direction
            {
                float x = module->headFrac.load() * W;
                int d = module->headDir.load();
                nvgBeginPath(vg);
                nvgMoveTo(vg, x, waveTop);
                nvgLineTo(vg, x, waveTop + waveH);
                nvgStrokeColor(vg, colH);
                nvgStrokeWidth(vg, 1.f);
                nvgStroke(vg);
                float ay = waveTop + 3.f;
                nvgBeginPath(vg);
                nvgMoveTo(vg, x + d * 4.f, ay);
                nvgLineTo(vg, x, ay - 2.f);
                nvgLineTo(vg, x, ay + 2.f);
                nvgClosePath(vg);
                nvgFillColor(vg, colH);
                nvgFill(vg);
            }
        }
        else {
            nvgBeginPath(vg);
            nvgMoveTo(vg, 0.f, mid);
            nvgLineTo(vg, W, mid);
            nvgStrokeColor(vg, nvgRGBA(0x80, 0x80, 0x80, 0x60));
            nvgStrokeWidth(vg, 0.5f);
            nvgStroke(vg);
        }

        // status line
        if (font) {
            nvgFontFaceId(vg, font->handle);
            nvgFontSize(vg, 9.f);
            float y = H - 2.f;
            nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
            nvgFillColor(vg, yellow);
            float x = nvgText(vg, 2.f, y, status.c_str(), NULL);
            if (!flags.empty()) {
                nvgFillColor(vg, colWarn);
                nvgText(vg, x, y, flags.c_str(), NULL);
            }
            nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_BASELINE);
            nvgFillColor(vg, grey);
            nvgText(vg, W - 2.f, y, name.c_str(), NULL);
        }
        TransparentWidget::drawLayer(args, layer);
    }

    // A click picks the slot under it as the region, a drag the slots (or,
    // with SNAP off, the stretch) it covers. It turns START and LEN, so it is
    // undone like a knob move. A click on the region already picked starts
    // it again, as TRIG does.
    float x0 = 0.f, x1 = 0.f;         // the drag, fractions of the display
    float oldStart = 0.f, oldLen = 0.f;
    bool dragging = false, same = false;

    // the slot holding fraction x of the buffer, from 0
    int slotUnder(float x) const {
        int n = (int)ov.starts.size();
        int k = (int)(std::upper_bound(ov.starts.begin(), ov.starts.end(), x) - ov.starts.begin()) - 1;
        return clamp(k, 0, std::max(0, n - 1));
    }

    // START and LEN for the span a..b of the display (a click: a == b)
    void valuesFor(float a, float b, float& start, float& len) const {
        int n = (int)ov.starts.size();
        bool snapped = module->params[Medulla::SNAP_PARAM].getValue() > 0.5f;
        float lo = std::min(a, b), hi = std::max(a, b);
        bool click = (hi - lo) * box.size.x < 2.f;
        int k0 = slotUnder(lo), k1 = click ? k0 : slotUnder(hi);
        if (snapped) {
            start = Medulla::slotIndexValue(k0, n);
            len = Medulla::slotIndexValue(k1 - k0, n);
        }
        else if (click) {
            start = ov.starts[k0];
            len = (k0 + 1 < n ? ov.starts[k0 + 1] : 1.f) - start;
        }
        else {
            start = lo;
            len = hi - lo;
        }
    }

    void apply(float a, float b) {
        float st, ln;
        valuesFor(a, b, st, ln);
        module->paramQuantities[Medulla::START_PARAM]->setValue(st);
        module->paramQuantities[Medulla::LEN_PARAM]->setValue(ln);
    }

    void onButton(const ButtonEvent& e) override {
        if (!module || e.action != GLFW_PRESS || e.button != GLFW_MOUSE_BUTTON_LEFT) return;
        if (!module->hasMaterial.load() || ov.starts.empty() || box.size.x <= 0.f) return;
        x0 = x1 = clamp(e.pos.x / box.size.x, 0.f, 1.f);
        oldStart = module->params[Medulla::START_PARAM].getValue();
        oldLen = module->params[Medulla::LEN_PARAM].getValue();
        // the same region as the one playing: a click on it restarts it
        float st, ln;
        valuesFor(x0, x0, st, ln);
        bool snapped = module->params[Medulla::SNAP_PARAM].getValue() > 0.5f;
        int n = (int)ov.starts.size();
        if (snapped)
            same = Medulla::slotIndexOf(oldStart, n) == Medulla::slotIndexOf(st, n) &&
                   Medulla::slotIndexOf(oldLen, n) == 0;
        else
            same = std::fabs(st - oldStart) < 1e-4f && std::fabs(ln - oldLen) < 1e-4f;
        dragging = true;
        module->picking.store(true);
        apply(x0, x1);
        e.consume(this);
    }

    void onDragHover(const DragHoverEvent& e) override {
        if (!dragging || e.origin != this || box.size.x <= 0.f) return;
        x1 = clamp(e.pos.x / box.size.x, 0.f, 1.f);
        apply(x0, x1);
        e.consume(this);
    }

    void onDragEnd(const DragEndEvent& e) override {
        if (!dragging || !module) return;
        dragging = false;
        module->picking.store(false);
        bool click = std::fabs(x1 - x0) * box.size.x < 2.f;
        if (click && same) {
            module->clickTrig.store(true);
            return;
        }
        float st = module->params[Medulla::START_PARAM].getValue();
        float ln = module->params[Medulla::LEN_PARAM].getValue();
        if (st == oldStart && ln == oldLen) return;
        history::ComplexAction* h = new history::ComplexAction;
        h->name = click ? "pick slot" : "pick region";
        const int ids[2] = { Medulla::START_PARAM, Medulla::LEN_PARAM };
        const float olds[2] = { oldStart, oldLen }, news[2] = { st, ln };
        for (int i = 0; i < 2; ++i) {
            history::ParamChange* c = new history::ParamChange;
            c->moduleId = module->id;
            c->paramId = ids[i];
            c->oldValue = olds[i];
            c->newValue = news[i];
            h->push(c);
        }
        APP->history->push(h);
    }

    void draw(const DrawArgs& args) override {
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, box.size.x, box.size.y, 2.f);
        nvgFillColor(args.vg, nvgRGB(0x11, 0x11, 0x11));
        nvgFill(args.vg);
        nvgStrokeColor(args.vg, nvgRGB(0x55, 0x55, 0x55));
        nvgStrokeWidth(args.vg, 0.8f);
        nvgStroke(args.vg);
    }
};
