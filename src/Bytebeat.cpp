// VCV Rack wrapper for the Bytebeat core. Keep this thin: map params and ports onto bytebeat::Inputs, turn
// button presses into engine events, and show the lights. Sound and control logic belong in dsp/ so the Pico 2
// firmware behaves the same.

#include "plugin.hpp"
#include "panel_layout.hpp"
#include "bytebeat/engine.h"

#include <osdialog.h>

#include <atomic>
#include <cstring>
#include <memory>

namespace bb = bytebeat;

struct Bytebeat : Module {
    // Append new ids at the end of each enum: saved patches store them by index.
    enum ParamId {
        ALGO_PARAM, PITCH_PARAM, SPREAD_PARAM, A_PARAM, B_PARAM, C_PARAM, FX_TIME_PARAM, FX_AMOUNT_PARAM,
        FX_BUTTON, LINK_BUTTON, EDIT_BUTTON,
        PARAMS_LEN
    };
    enum InputId {
        ALGO_CV, A_CV, B_CV, C_CV, PITCH_CV, SPREAD_CV, TIME_CV, FX_CV, RESET_INPUT, CLOCK_INPUT,
        INPUTS_LEN
    };
    enum OutputId { OUT_A, OUT_B, OUTPUTS_LEN };
    enum LightId {
        ALGO8_LIGHT, ALGO4_LIGHT, ALGO2_LIGHT, ALGO1_LIGHT,
        FX_DELAY_LIGHT, FX_XMOD_LIGHT, FX_CRUSH_LIGHT,
        STATUS_LIGHT_GREEN, STATUS_LIGHT_RED,   // one red/green LED, as on the hardware
        LIGHTS_LEN
    };

    bb::Engine engine;
    // Custom equations. The audio thread picks up a new set between samples; old ones stay until the module goes,
    // because it may still be playing one.
    std::vector<std::unique_ptr<bb::CustomSet>> customSets;
    std::atomic<const bb::CustomSet*> custom{nullptr};
    std::string customPath;

    bool loadCustom(const std::string& path) {
        std::vector<uint8_t> file;
        try { file = system::readFile(path); } catch (Exception&) { return false; }
        auto set = std::make_unique<bb::CustomSet>();
        if (!set->loadUf2(file.data(), file.size())) return false;
        customPath = path;
        custom = set.get();
        customSets.push_back(std::move(set));
        return true;
    }
    dsp::BooleanTrigger linkButton, editButton;
    dsp::SchmittTrigger resetIn, clockIn;
    dsp::ClockDivider lightDivider;
    bool dcBlock = true;                 // as the hardware firmware: its output is DC coupled, DC removed in code
    float dcX[2] = {}, dcY[2] = {}, dcK = 0.9995f;
    float blink = 0.f;

    Bytebeat() {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        configParam(ALGO_PARAM, 0.f, bb::kNumEquations - 1, 0.f, "Equation")->snapEnabled = true;
        configParam(PITCH_PARAM, 0.f, 1.f, 5.f / 7.f, "Pitch (sample rate)", " Hz", 128.f, 256.f);
        configParam(SPREAD_PARAM, 0.f, 1.f, 0.f, "Spread (channel B)", "%", 0.f, 100.f);
        configParam(A_PARAM, 0.f, 1.f, 0.5f, "Variable A", "%", 0.f, 100.f);
        configParam(B_PARAM, 0.f, 1.f, 0.5f, "Variable B", "%", 0.f, 100.f);
        configParam(C_PARAM, 0.f, 1.f, 0.5f, "Variable C", "%", 0.f, 100.f);
        configParam(FX_TIME_PARAM, 0.f, 1.f, 0.5f, "FX time / operator / hold / cutoff / decay", "%", 0.f, 100.f);
        configParam(FX_AMOUNT_PARAM, 0.f, 1.f, 0.f, "FX amount / bits / resonance / level", "%", 0.f, 100.f);
        configButton(FX_BUTTON, "FX (tap = next, hold = keep on)");
        configButton(LINK_BUTTON, "Link channels");
        configButton(EDIT_BUTTON, "Edit channel A / B (free mode)");
        configInput(ALGO_CV, "Equation CV (±5 V = ±8 steps)");
        configInput(A_CV, "A CV");
        configInput(B_CV, "B CV");
        configInput(C_CV, "C CV");
        configInput(PITCH_CV, "Pitch CV (1 V/oct)");
        configInput(SPREAD_CV, "Spread CV");
        configInput(TIME_CV, "FX time CV");
        configInput(FX_CV, "FX amount CV (low pass gate: a trigger plucks it)");
        configInput(RESET_INPUT, "Reset (t = 0)");
        configInput(CLOCK_INPUT, "Clock (delay time; the equations too, with Clock sync in the menu)");
        configOutput(OUT_A, "Channel A");
        configOutput(OUT_B, "Channel B");
        lightDivider.setDivision(64);
        onSampleRateChange();
    }

    void onSampleRateChange() override {
        const float fs = APP->engine->getSampleRate();
        engine.init(fs);
        dcK = std::exp(-2.f * M_PI * 8.f / fs);   // 8 Hz high-pass, like the output capacitor
    }

    void process(const ProcessArgs& args) override {
        engine.custom = custom;
        bb::Inputs& in = engine.in;
        in.knob[bb::K_ALGO] = (params[ALGO_PARAM].getValue() + 0.5f) / bb::kNumEquations;
        in.knob[bb::K_A] = params[A_PARAM].getValue();
        in.knob[bb::K_B] = params[B_PARAM].getValue();
        in.knob[bb::K_C] = params[C_PARAM].getValue();
        in.knob[bb::K_PITCH] = params[PITCH_PARAM].getValue();
        in.spread = params[SPREAD_PARAM].getValue();
        in.fxTime = params[FX_TIME_PARAM].getValue();
        in.fxAmount = params[FX_AMOUNT_PARAM].getValue();
        in.cvAlgo = inputs[ALGO_CV].getVoltage();
        in.cvA = inputs[A_CV].getVoltage();
        in.cvB = inputs[B_CV].getVoltage();
        in.cvC = inputs[C_CV].getVoltage();
        in.cvPitch = inputs[PITCH_CV].getVoltage();
        in.cvSpread = inputs[SPREAD_CV].getVoltage();
        in.cvTime = inputs[TIME_CV].getVoltage();
        in.cvFx = inputs[FX_CV].getVoltage();
        in.reset = resetIn.process(inputs[RESET_INPUT].getVoltage(), 0.5f, 1.5f);
        in.clock = clockIn.process(inputs[CLOCK_INPUT].getVoltage(), 0.5f, 1.5f);
        in.clockPatched = inputs[CLOCK_INPUT].isConnected();
        in.fxButton = params[FX_BUTTON].getValue() > 0.f;
        if (linkButton.process(params[LINK_BUTTON].getValue() > 0.f)) engine.pressLink();
        if (editButton.process(params[EDIT_BUTTON].getValue() > 0.f)) engine.pressEdit();

        float y[2];
        engine.process(y[0], y[1]);
        for (int i = 0; i < 2; i++) {
            if (dcBlock) {
                dcY[i] = y[i] - dcX[i] + dcK * dcY[i];
                dcX[i] = y[i];
                y[i] = dcY[i];
            }
        }
        outputs[OUT_A].setVoltage(5.f * y[0]);
        outputs[OUT_B].setVoltage(5.f * y[1]);

        if (lightDivider.process()) {
            const float dt = args.sampleTime * lightDivider.getDivision();
            blink = std::fmod(blink + dt * 4.f, 1.f);
            const bb::Lights l = engine.lights();
            for (int bit = 0; bit < 4; bit++)
                lights[ALGO8_LIGHT + bit].setBrightness((l.algo >> (3 - bit)) & 1 ? 1.f : 0.f);
            lights[FX_DELAY_LIGHT].setBrightness((l.fxBits >> 2) & 1);
            lights[FX_XMOD_LIGHT].setBrightness((l.fxBits >> 1) & 1);
            lights[FX_CRUSH_LIGHT].setBrightness(l.fxBits & 1);
            // Status: green = editing A, red = editing B, both (amber) = linked. Blinks while a knob waits for pickup.
            const float on = (l.pickupPending && blink > 0.5f) ? 0.15f : 1.f;
            lights[STATUS_LIGHT_GREEN].setBrightness(l.editA ? on : 0.f);
            lights[STATUS_LIGHT_RED].setBrightness(l.editB ? on : 0.f);
        }
    }

    json_t* dataToJson() override {
        const bb::State& s = engine.state;
        json_t* root = json_object();
        json_object_set_new(root, "linked", json_boolean(s.linked));
        json_object_set_new(root, "editB", json_boolean(s.editB));
        json_object_set_new(root, "spread", json_integer((int)s.spread));
        json_object_set_new(root, "fxSelected", json_integer((int)s.fx));
        json_object_set_new(root, "fxHeld", json_integer(s.fxHeld));
        json_t* fxStored = json_array();
        for (int f = 0; f < bb::kNumFx; f++)
            for (int k = 0; k < 2; k++) json_array_append_new(fxStored, json_real(s.fxStored[f][k]));
        json_object_set_new(root, "fxStored", fxStored);
        json_object_set_new(root, "cvTarget", json_integer((int)s.cvTarget));
        json_object_set_new(root, "equationSet", json_integer((int)s.set));
        json_object_set_new(root, "clockSync", json_integer((int)s.sync));
        if (!customPath.empty()) json_object_set_new(root, "customPath", json_string(customPath.c_str()));
        json_object_set_new(root, "dcBlock", json_boolean(dcBlock));
        json_t* stored = json_array();
        for (int c = 0; c < 2; c++)
            for (int k = 0; k < bb::K_CHANNEL_COUNT; k++) json_array_append_new(stored, json_real(s.stored[c][k]));
        json_object_set_new(root, "stored", stored);
        return root;
    }

    void dataFromJson(json_t* root) override {
        bb::State& s = engine.state;
        if (json_t* j = json_object_get(root, "linked")) s.linked = json_boolean_value(j);
        if (json_t* j = json_object_get(root, "editB")) s.editB = json_boolean_value(j);
        if (json_t* j = json_object_get(root, "spread"))
            s.spread = (bb::Spread)clamp((int)json_integer_value(j), 0, (int)bb::Spread::Count - 1);
        if (json_t* j = json_object_get(root, "fx")) {   // patches from before the effect chain
            const bb::Fx old[3] = {bb::Fx::Delay, bb::Fx::Xmod, bb::Fx::Crush};
            s.fx = old[clamp((int)json_integer_value(j), 0, 2)];
        }
        if (json_t* j = json_object_get(root, "fxSelected")) s.fx = (bb::Fx)clamp((int)json_integer_value(j), 0, bb::kNumFx - 1);
        if (json_t* j = json_object_get(root, "fxHeld")) s.fxHeld = json_integer_value(j) & ((1 << bb::kNumFx) - 2);
        if (json_t* a = json_object_get(root, "fxStored"))
            for (int f = 0; f < bb::kNumFx; f++)
                for (int k = 0; k < 2; k++)
                    if (json_t* v = json_array_get(a, f * 2 + k)) s.fxStored[f][k] = clamp((float)json_number_value(v), 0.f, 1.f);
        if (json_t* j = json_object_get(root, "cvTarget")) s.cvTarget = (bb::CvTarget)(json_integer_value(j) ? 1 : 0);
        json_t* setJ = json_object_get(root, "equationSet");   // missing in patches from when GlitchStorm was the only set
        s.set = setJ ? (bb::Set)clamp((int)json_integer_value(setJ), 0, (int)bb::Set::Count - 1) : bb::Set::GlitchStorm;
        json_t* syncJ = json_object_get(root, "clockSync");
        s.sync = syncJ ? (bb::ClockSync)clamp((int)json_integer_value(syncJ), 0, (int)bb::ClockSync::Count - 1) : bb::ClockSync::Off;
        if (json_t* j = json_object_get(root, "customPath"))
            if (!loadCustom(json_string_value(j))) customPath = json_string_value(j);   // moved: keep the path in the patch
        if (json_t* j = json_object_get(root, "dcBlock")) dcBlock = json_boolean_value(j);
        if (json_t* a = json_object_get(root, "stored"))
            for (int c = 0; c < 2; c++)
                for (int k = 0; k < bb::K_CHANNEL_COUNT; k++)
                    if (json_t* v = json_array_get(a, c * bb::K_CHANNEL_COUNT + k)) s.stored[c][k] = json_number_value(v);
    }

    void onReset(const ResetEvent& e) override {
        Module::onReset(e);
        engine.state = bb::State();
    }
};

static Vec mm(panel::Mm p) { return mm2px(Vec(p.x, p.y)); }

struct BytebeatWidget : ModuleWidget {
    explicit BytebeatWidget(Bytebeat* module) {
        setModule(module);
        setPanel(createPanel(asset::plugin(pluginInstance, "res/Bytebeat.svg")));
        addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
        addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
        addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
        addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

        addParam(createParamCentered<RoundBlackKnob>(mm(panel::kAlgoKnob), module, Bytebeat::ALGO_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm(panel::kPitchKnob), module, Bytebeat::PITCH_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm(panel::kSpreadKnob), module, Bytebeat::SPREAD_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm(panel::kAKnob), module, Bytebeat::A_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm(panel::kBKnob), module, Bytebeat::B_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm(panel::kCKnob), module, Bytebeat::C_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm(panel::kFxTimeKnob), module, Bytebeat::FX_TIME_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm(panel::kFxAmountKnob), module, Bytebeat::FX_AMOUNT_PARAM));
        addParam(createParamCentered<VCVButton>(mm(panel::kFxButton), module, Bytebeat::FX_BUTTON));
        addParam(createParamCentered<VCVButton>(mm(panel::kLinkButton), module, Bytebeat::LINK_BUTTON));
        addParam(createParamCentered<VCVButton>(mm(panel::kEditButton), module, Bytebeat::EDIT_BUTTON));
        addChild(createLightCentered<MediumLight<GreenRedLight>>(mm(panel::kStatusLight), module, Bytebeat::STATUS_LIGHT_GREEN));

        addChild(createLightCentered<SmallLight<RedLight>>(mm(panel::kAlgo8Light), module, Bytebeat::ALGO8_LIGHT));
        addChild(createLightCentered<SmallLight<RedLight>>(mm(panel::kAlgo4Light), module, Bytebeat::ALGO4_LIGHT));
        addChild(createLightCentered<SmallLight<RedLight>>(mm(panel::kAlgo2Light), module, Bytebeat::ALGO2_LIGHT));
        addChild(createLightCentered<SmallLight<RedLight>>(mm(panel::kAlgo1Light), module, Bytebeat::ALGO1_LIGHT));
        addChild(createLightCentered<SmallLight<YellowLight>>(mm(panel::kFxDelayLight), module, Bytebeat::FX_DELAY_LIGHT));
        addChild(createLightCentered<SmallLight<YellowLight>>(mm(panel::kFxXmodLight), module, Bytebeat::FX_XMOD_LIGHT));
        addChild(createLightCentered<SmallLight<YellowLight>>(mm(panel::kFxCrushLight), module, Bytebeat::FX_CRUSH_LIGHT));

        addInput(createInputCentered<PJ301MPort>(mm(panel::kAlgoCvIn), module, Bytebeat::ALGO_CV));
        addInput(createInputCentered<PJ301MPort>(mm(panel::kACvIn), module, Bytebeat::A_CV));
        addInput(createInputCentered<PJ301MPort>(mm(panel::kBCvIn), module, Bytebeat::B_CV));
        addInput(createInputCentered<PJ301MPort>(mm(panel::kCCvIn), module, Bytebeat::C_CV));
        addInput(createInputCentered<PJ301MPort>(mm(panel::kPitchCvIn), module, Bytebeat::PITCH_CV));
        addInput(createInputCentered<PJ301MPort>(mm(panel::kSpreadCvIn), module, Bytebeat::SPREAD_CV));
        addInput(createInputCentered<PJ301MPort>(mm(panel::kTimeCvIn), module, Bytebeat::TIME_CV));
        addInput(createInputCentered<PJ301MPort>(mm(panel::kFxCvIn), module, Bytebeat::FX_CV));
        addInput(createInputCentered<PJ301MPort>(mm(panel::kResetIn), module, Bytebeat::RESET_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm(panel::kClockIn), module, Bytebeat::CLOCK_INPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm(panel::kOutAOut), module, Bytebeat::OUT_A));
        addOutput(createOutputCentered<PJ301MPort>(mm(panel::kOutBOut), module, Bytebeat::OUT_B));
    }

    void appendContextMenu(Menu* menu) override {
        auto* module = getModule<Bytebeat>();
        if (!module) return;
        bb::State& s = module->engine.state;
        menu->addChild(new MenuSeparator);
        menu->addChild(createIndexSubmenuItem(
            "Equations", {"GlitchStorm", "Originals", module->custom ? "Custom: " + system::getFilename(module->customPath) : "Custom (none loaded)"},
            [&s]() { return (size_t)s.set; }, [&s](size_t i) { s.set = (bb::Set)i; }));
        menu->addChild(createMenuItem("Load custom equations…", "", [=]() {
            osdialog_filters* filters = osdialog_filters_parse("Bytebeat equations:uf2");
            const std::string dir = module->customPath.empty() ? "" : system::getDirectory(module->customPath);
            char* path = osdialog_file(OSDIALOG_OPEN, dir.empty() ? nullptr : dir.c_str(), nullptr, filters);
            osdialog_filters_free(filters);
            if (!path) return;
            if (module->loadCustom(path)) module->engine.state.set = bb::Set::Custom;
            else osdialog_message(OSDIALOG_WARNING, OSDIALOG_OK, "That isn't an equation file from the Bytebeat editor page, or it's damaged.");
            std::free(path);
        }));
        menu->addChild(createIndexSubmenuItem(
            "Clock sync", {"Off (delay time only)", "Split: CLOCK = rhythm, PITCH = tone", "Octaves: PITCH in octaves of the clock"},
            [&s]() { return (size_t)s.sync; }, [&s](size_t i) { s.sync = (bb::ClockSync)i; }));
        menu->addChild(createSubmenuItem("Effects kept on", "", [&s](Menu* sub) {
            const char* names[bb::kNumFx] = {"", "BIT: bitcrush", "XOR: cross-mod", "BIT + XOR: filter", "DLY: delay", "DLY + XOR: low pass gate"};
            for (int f = 1; f < bb::kNumFx; f++)
                sub->addChild(createBoolMenuItem(names[f], "", [&s, f]() { return (s.fxHeld >> f) & 1; },
                                                 [&s, f](bool on) { s.fxHeld = on ? s.fxHeld | (1 << f) : s.fxHeld & ~(1 << f); }));
        }));
        menu->addChild(createIndexSubmenuItem(
            "SPREAD (linked)", {"Offset t (echo / width)", "Detune (drift)", "Shift A/B/C", "Neighbour equation"},
            [&s]() { return (size_t)s.spread; }, [&s](size_t i) { s.spread = (bb::Spread)i; }));
        menu->addChild(createIndexSubmenuItem(
            "CV in free mode", {"Both channels", "Channel A only"}, [&s]() { return (size_t)s.cvTarget; },
            [&s](size_t i) { s.cvTarget = (bb::CvTarget)i; }));
        menu->addChild(createBoolPtrMenuItem("Remove DC (as the hardware, by default)", "", &module->dcBlock));
    }
};

Model* modelBytebeat = createModel<Bytebeat, BytebeatWidget>("Bytebeat");
