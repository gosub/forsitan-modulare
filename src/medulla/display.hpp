// medulla/display.hpp - the display: the buffer, H and P, the hits, the region and the heads; a click picks a slot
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
            int si = module->slotIndex.load();
            if (si > 0 && module->hasMaterial.load())
                status += string::f("  SLOT %d/%d", si, module->slotTotal.load());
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

            // the region: the loop, or the slot chosen, brighter
            float la = module->loopA.load() * W, lb = module->loopB.load() * W;
            bool slot = module->slotIndex.load() > 0;
            nvgBeginPath(vg);
            nvgRect(vg, la, waveTop, std::max(1.f, lb - la), waveH);
            nvgFillColor(vg, nvgRGBA(0xff, 0xd5, 0x00, slot ? 0x30 : 0x18));
            nvgFill(vg);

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
            // the heads, each with an arrow for its direction (one in BEAT,
            // where both parts share a cursor)
            const NVGcolor heads[COMP_COUNT] = { colH, colP };
            for (int k = 0; k < (beatMode ? 1 : COMP_COUNT); ++k) {
                float x = module->headFrac[k].load() * W;
                int d = module->headDir[k].load();
                nvgBeginPath(vg);
                nvgMoveTo(vg, x, waveTop);
                nvgLineTo(vg, x, waveTop + waveH);
                nvgStrokeColor(vg, heads[k]);
                nvgStrokeWidth(vg, 1.f);
                nvgStroke(vg);
                float ay = waveTop + 3.f + 4.f * k;
                nvgBeginPath(vg);
                nvgMoveTo(vg, x + d * 4.f, ay);
                nvgLineTo(vg, x, ay - 2.f);
                nvgLineTo(vg, x, ay + 2.f);
                nvgClosePath(vg);
                nvgFillColor(vg, heads[k]);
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

    // A click picks the slot under it as the region; it turns the SLOT
    // knob, so it can be undone like any knob. A click on the slot already
    // picked starts it again, as TRIG does; the knob full left is the loop.
    void onButton(const ButtonEvent& e) override {
        if (!module || e.action != GLFW_PRESS || e.button != GLFW_MOUSE_BUTTON_LEFT) return;
        if (!module->hasMaterial.load() || ov.starts.empty() || box.size.x <= 0.f) return;
        float x = clamp(e.pos.x / box.size.x, 0.f, 1.f);
        int n = (int)ov.starts.size();
        int k = (int)(std::upper_bound(ov.starts.begin(), ov.starts.end(), x) - ov.starts.begin());
        k = clamp(k, 1, n);   // slot k, counted from 1
        ParamQuantity* pq = module->paramQuantities[Medulla::SLOT_PARAM];
        float old = pq->getValue();
        if (module->slotIndex.load() == k) {
            module->clickTrig.store(true);
            e.consume(this);
            return;
        }
        float v = Medulla::slotValue(k, n);
        pq->setValue(v);
        history::ParamChange* h = new history::ParamChange;
        h->name = "pick slot";
        h->moduleId = module->id;
        h->paramId = Medulla::SLOT_PARAM;
        h->oldValue = old;
        h->newValue = v;
        APP->history->push(h);
        e.consume(this);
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
