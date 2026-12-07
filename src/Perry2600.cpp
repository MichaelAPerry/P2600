#include <rack.hpp>

#include <atomic>

#include "Voice.hpp"
#include "Panel.hpp"

using namespace rack;

namespace {

struct Perry2600 : Module {
	enum ParamId {
		VCO_PARAM,
		MIX_LEVEL = VCO_PARAM + 3 * perry::oscillatorCount,
		CUTOFF = MIX_LEVEL + perry::mixerChannelCount,
		RESONANCE, FILTER_CV, FILTER_MODE,
		NOISE_COLOR, CLOCK_RATE,
		AR_ATTACK, AR_RELEASE, ATTACK, DECAY, SUSTAIN, RELEASE,
		VCA_BIAS, VCA_ENVELOPE, VCA_CV,
		FILTER_MIX, SPRING_MIX, VOLUME,
		PREAMP_GAIN, FOLLOWER_SPEED, CV_A, CV_B, LAG,
		VCO_EXT_PARAM,
		CUTOFF_FINE = VCO_EXT_PARAM + 5 * perry::oscillatorCount,
		SYNC_2, SYNC_3, KEY_TRACK, FILTER_VCO, ADSR_TIME, AR_TIME, MANUAL_GATE, AR_CLOCK,
		VCA_AUDIO, VCA_RING, VCA_AR, OUTPUT_VCA, PAN, REVERB_BALANCE,
		PREAMP_RANGE, FOLLOWER_LEVEL, RING_A_LEVEL, RING_B_LEVEL, RING_AC,
		NOISE_LEVEL, SAMPLE_LEVEL, CV_BIAS, GLIDE, GLIDE_MOMENTARY, DUO, MULTI_TRIGGER,
		NOTE_REPEAT, GLIDE_TIME, LFO_RATE, VIBRATO_DELAY, VIBRATO_DEPTH,
		NUM_PARAMS
	};
	enum InputId {
		VCO_IN,
		MIX_IN = VCO_IN + 2 * perry::oscillatorCount,
		FILTER_IN = MIX_IN + perry::mixerChannelCount,
		CUTOFF_IN, RESONANCE_IN,
		RING_A_IN, RING_B_IN, SAMPLE_IN, CLOCK_IN,
		GATE_IN, RETRIGGER_IN, AR_GATE_IN,
		VCA_IN, ENVELOPE_IN, VCA_CV_IN,
		DRY_IN, PREAMP_IN, CV_A_IN, CV_B_IN, LAG_IN, SWITCH_A_IN, SWITCH_B_IN, SWITCH_CLOCK_IN,
		VCO_EXT_IN,
		FILTER_KEY_IN = VCO_EXT_IN + 3 * perry::oscillatorCount,
		FILTER_VCO_IN, VCA_RING_IN, VCA_AR_IN, OUTPUT_VCA_IN, OUTPUT_FILTER_IN, LEFT_RETURN_IN, RIGHT_RETURN_IN,
		FOLLOWER_IN, CV_ONE_IN, CV_THREE_IN, CV_FIVE_IN, CV_SIX_IN, MULTIPLE_IN, SWITCH_COMMON_IN,
		KEY_PITCH_IN, UPPER_PITCH_IN, KEY_GATE_IN, KEY_TRIGGER_IN, VIBRATO_IN,
		NUM_INPUTS
	};
	enum OutputId {
		VCO_OUT,
		MIX_OUT = VCO_OUT + perry::waveformCount * perry::oscillatorCount,
		FILTER_OUT, NOISE_OUT, RING_OUT, HOLD_OUT, CLOCK_OUT,
		AR_OUT, ADSR_OUT, VCA_OUT, WET_OUT, LEFT_OUT, RIGHT_OUT,
		PREAMP_OUT, FOLLOWER_OUT, CV_MIX_OUT, LAG_OUT, SWITCH_OUT,
		CV_SECOND_OUT, SWITCH_A_OUT, SWITCH_B_OUT, MULT_1_OUT, MULT_2_OUT, MULT_3_OUT, OUTPUT_MIX_OUT, PHONES_OUT,
		KEY_PITCH_OUT, UPPER_PITCH_OUT, KEY_GATE_OUT, KEY_TRIGGER_OUT, LFO_SINE_OUT, LFO_PULSE_OUT, LFO_DELAYED_OUT,
		NUM_OUTPUTS
	};
	enum LightId { SIGNAL_LIGHT, NUM_LIGHTS };

	perry::Voice voice;
	perry::Controls controls;
	perry::PanelSkin skin = perry::PanelSkin::Black;
	std::atomic<bool> classicRouting{true};

	Perry2600() {
		config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
		controls.cvA = 0.f;
		controls.cvB = 0.f;
		controls.vco[0].width = .4f;
		for (std::size_t i = 0; i < perry::oscillatorCount; ++i) {
			const std::string name = "Oscillator " + std::to_string(i + 1);
			const int p = VCO_PARAM + 3 * i;
			configParam(p, -24.f, 24.f, controls.vco[i].tune, name + " tuning", " semitones");
			configPercent(p + 1, -1.f, 1.f, controls.vco[i].fm, name + " FM amount");
			configPercent(p + 2, .05f, .95f, controls.vco[i].width, name + " pulse width");
			configInput(VCO_IN + 2 * i, name + (i == 0 ? " / keyboard pitch (1 V/oct)" : " pitch override (1 V/oct)"));
			configInput(VCO_IN + 2 * i + 1, name + " exponential FM");
			const int o = VCO_OUT + perry::waveformCount * i;
			configOutput(o + perry::Sine, name + " sine");
			configOutput(o + perry::Triangle, name + " triangle");
			configOutput(o + perry::Saw, name + " saw");
			configOutput(o + perry::Pulse, name + " pulse");

			const int extra = VCO_EXT_PARAM + 5 * i;
			configParam(extra, -5.f, 5.f, controls.vco[i].range, name + " initial frequency", " octaves");
			configSwitch(extra + 1, 0.f, 1.f, 0.f, name + " range", {"Audio", "Low frequency"});
			configPercent(extra + 2, -1.f, 1.f, controls.vco[i].fm2, name + " ADSR FM amount");
			configPercent(extra + 3, -1.f, 1.f, controls.vco[i].fm3, name + " third FM amount");
			configPercent(extra + 4, -1.f, 1.f, controls.vco[i].pwm, name + " pulse modulation amount");
			const int port = VCO_EXT_IN + 3 * i;
			configInput(port, name + " FM 2 (ADSR normal)");
			configInput(port + 1, name + " FM 3");
			configInput(port + 2, name + " pulse-width modulation");
		}
		const std::array<std::string, perry::mixerChannelCount> sources{
			"Oscillator 1", "Oscillator 2", "Oscillator 3", "Noise", "Ring modulator", "Preamp"
		};
		for (std::size_t i = 0; i < sources.size(); ++i) {
			configPercent(MIX_LEVEL + i, 0.f, 1.f, controls.mixer[i], sources[i] + " mixer level");
			configInput(MIX_IN + i, sources[i] + " mixer channel override");
		}
		configParam(CUTOFF, 0.f, 1.f, controls.cutoff, "Filter cutoff", " Hz", 1024.f, 20.f);
		configPercent(RESONANCE, 0.f, 1.f, controls.resonance, "Filter resonance");
		configPercent(FILTER_CV, -1.f, 1.f, controls.filterCv, "Cutoff CV amount");
		configSwitch(FILTER_MODE, 0.f, 1.f, 0.f, "Filter mode", {"4012-style ladder", "4072-style cascade"});
		configPercent(NOISE_COLOR, 0.f, 1.f, controls.noiseColor, "Noise color");
		configParam(CLOCK_RATE, 0.f, 1.f, controls.clockRate, "Internal clock rate", " Hz", 512.f, .1f);
		configTime(AR_ATTACK, controls.arAttack, "AR attack");
		configTime(AR_RELEASE, controls.arRelease, "AR release");
		configTime(ATTACK, controls.attack, "ADSR attack");
		configTime(DECAY, controls.decay, "ADSR decay");
		configPercent(SUSTAIN, 0.f, 1.f, controls.sustain, "ADSR sustain");
		configTime(RELEASE, controls.release, "ADSR release");
		configPercent(VCA_BIAS, 0.f, 1.f, controls.bias, "VCA initial gain");
		configPercent(VCA_ENVELOPE, -1.f, 1.f, controls.envelopeAmount, "VCA envelope amount");
		configPercent(VCA_CV, -1.f, 1.f, controls.vcaCv, "VCA additional CV amount");
		configPercent(FILTER_MIX, 0.f, 1.f, controls.filterMix, "Filter direct to output");
		configPercent(SPRING_MIX, 0.f, 1.f, controls.springMix, "Spring return level");
		configPercent(VOLUME, 0.f, 1.f, controls.volume, "Output level");
		configPercent(PREAMP_GAIN, 0.f, 1.f, controls.preampGain, "Preamp gain");
		configParam(FOLLOWER_SPEED, 0.f, 1.f, controls.followerSpeed, "Envelope follower speed", " Hz", 128.f, 2.f);
		configPercent(CV_A, -1.f, 1.f, controls.cvA, "Voltage processor A amount");
		configPercent(CV_B, -1.f, 1.f, controls.cvB, "Voltage processor B amount");
		configTime(LAG, controls.lag, "Lag time constant");
		configParam(CUTOFF_FINE, -.5f, .5f, controls.cutoffFine, "Filter fine tuning", " octaves");
		configSwitch(SYNC_2, 0.f, 1.f, 0.f, "Oscillator 2 hard sync", {"Off", "Oscillator 1"});
		configSwitch(SYNC_3, 0.f, 1.f, 0.f, "Oscillator 3 hard sync", {"Off", "Oscillator 1"});
		configPercent(KEY_TRACK, -1.f, 1.f, controls.filterKey, "Filter keyboard tracking");
		configPercent(FILTER_VCO, -1.f, 1.f, controls.filterVco, "Filter oscillator 2 modulation");
		configSwitch(ADSR_TIME, 0.f, 2.f, 1.f, "ADSR time factor", {"×0.5", "×1", "×2"});
		configSwitch(AR_TIME, 0.f, 2.f, 1.f, "AR time factor", {"×0.5", "×1", "×2"});
		configButton(MANUAL_GATE, "Manual envelope gate");
		configSwitch(AR_CLOCK, 0.f, 1.f, 0.f, "AR gate source", {"Keyboard", "Sample and hold clock"});
		configPercent(VCA_AUDIO, 0.f, 1.f, controls.vcaAudio, "VCA filter audio level");
		configPercent(VCA_RING, 0.f, 1.f, controls.vcaRing, "VCA ring modulator audio level");
		configPercent(VCA_AR, -1.f, 1.f, controls.vcaAr, "VCA linear AR amount");
		configPercent(OUTPUT_VCA, 0.f, 1.f, controls.outputVca, "VCA level in output mixer");
		configPercent(PAN, -1.f, 1.f, controls.pan, "Output mixer pan");
		configPercent(REVERB_BALANCE, -1.f, 1.f, controls.reverbBalance, "Spring return balance");
		configSwitch(PREAMP_RANGE, 0.f, 2.f, 0.f, "Preamp gain range", {"×10", "×100", "×1000"});
		configPercent(FOLLOWER_LEVEL, 0.f, 2.f, controls.followerLevel, "Envelope follower level");
		configPercent(RING_A_LEVEL, 0.f, 1.f, controls.ringA, "Ring modulator A level");
		configPercent(RING_B_LEVEL, 0.f, 1.f, controls.ringB, "Ring modulator B level");
		configSwitch(RING_AC, 0.f, 1.f, 0.f, "Ring modulator coupling", {"DC", "Audio"});
		configPercent(NOISE_LEVEL, 0.f, 1.f, controls.noiseLevel, "Noise level");
		configPercent(SAMPLE_LEVEL, 0.f, 1.f, controls.sampleLevel, "Sample and hold level");
		configPercent(CV_BIAS, -1.f, 1.f, controls.cvBias, "Voltage processor input 6 amount");
		configSwitch(GLIDE, 0.f, 1.f, 0.f, "Portamento", {"Off", "On"});
		configButton(GLIDE_MOMENTARY, "Momentary portamento");
		configSwitch(DUO, 0.f, 1.f, 0.f, "Keyboard voice mode", {"Mono", "Duo"});
		configSwitch(MULTI_TRIGGER, 0.f, 1.f, 0.f, "Keyboard retrigger", {"Single", "Multiple"});
		configSwitch(NOTE_REPEAT, 0.f, 2.f, 0.f, "Keyboard repeat", {"Off", "While gated", "Auto"});
		configTime(GLIDE_TIME, controls.glideTime, "Portamento time");
		configParam(LFO_RATE, 0.f, 1.f, controls.lfoRate, "Keyboard LFO speed", " Hz", 256.f, .1f);
		configTime(VIBRATO_DELAY, controls.vibratoDelay, "Vibrato delay");
		configPercent(VIBRATO_DEPTH, 0.f, 1.f, controls.vibratoDepth, "Vibrato depth");

		configInput(FILTER_IN, "Filter audio override");
		configInput(CUTOFF_IN, "Filter cutoff CV (1 V/oct at full amount)");
		configInput(RESONANCE_IN, "Filter resonance CV");
		configInput(RING_A_IN, "Ring modulator A (oscillator 1 normal)");
		configInput(RING_B_IN, "Ring modulator B (oscillator 2 sine normal)");
		configInput(SAMPLE_IN, "Sample and hold signal (noise normal)");
		configInput(CLOCK_IN, "Sample and hold clock override");
		configInput(GATE_IN, "Keyboard gate");
		configInput(RETRIGGER_IN, "Envelope retrigger");
		configInput(AR_GATE_IN, "AR gate override");
		configInput(VCA_IN, "VCA audio override");
		configInput(ENVELOPE_IN, "VCA envelope override");
		configInput(VCA_CV_IN, "Additional VCA CV");
		configInput(DRY_IN, "Output dry signal override");
		configInput(PREAMP_IN, "Preamp audio");
		configInput(CV_A_IN, "Voltage processor A");
		configInput(CV_B_IN, "Voltage processor B");
		configInput(LAG_IN, "Lag input (envelope follower normal in classic routing)");
		configInput(SWITCH_A_IN, "Electronic switch A");
		configInput(SWITCH_B_IN, "Electronic switch B");
		configInput(SWITCH_CLOCK_IN, "Electronic switch clock override");
		configInput(FILTER_KEY_IN, "Filter keyboard CV override");
		configInput(FILTER_VCO_IN, "Filter oscillator 2 CV override");
		configInput(VCA_RING_IN, "VCA ring modulator audio override");
		configInput(VCA_AR_IN, "VCA linear AR CV override");
		configInput(OUTPUT_VCA_IN, "Output mixer VCA source override");
		configInput(OUTPUT_FILTER_IN, "Output mixer filter source override");
		configInput(LEFT_RETURN_IN, "Left direct input");
		configInput(RIGHT_RETURN_IN, "Right direct input");
		configInput(FOLLOWER_IN, "Envelope follower input (preamp normal)");
		configInput(CV_ONE_IN, "First inverter input 1");
		configInput(CV_THREE_IN, "First inverter input 3");
		configInput(CV_FIVE_IN, "Second inverter input 5");
		configInput(CV_SIX_IN, "Second inverter input 6 (+10 V normal)");
		configInput(MULTIPLE_IN, "Multiple input");
		configInput(SWITCH_COMMON_IN, "Electronic switch common input (routes to A or B)");
		configInput(KEY_PITCH_IN, "Keyboard pitch (1 V/oct)");
		configInput(UPPER_PITCH_IN, "Upper voice pitch (1 V/oct)");
		configInput(KEY_GATE_IN, "Keyboard gate input");
		configInput(KEY_TRIGGER_IN, "Keyboard trigger input for multiple triggering");
		configInput(VIBRATO_IN, "External vibrato (delayed LFO normal)");

		configOutput(MIX_OUT, "Mixer");
		configOutput(FILTER_OUT, "Low-pass filter");
		configOutput(NOISE_OUT, "Noise");
		configOutput(RING_OUT, "Ring modulator");
		configOutput(HOLD_OUT, "Sample and hold");
		configOutput(CLOCK_OUT, "Internal clock");
		configOutput(AR_OUT, "AR envelope");
		configOutput(ADSR_OUT, "ADSR envelope");
		configOutput(VCA_OUT, "VCA");
		configOutput(WET_OUT, "Mono spring return");
		configOutput(LEFT_OUT, "Left audio");
		configOutput(RIGHT_OUT, "Right audio");
		configOutput(PREAMP_OUT, "Preamp");
		configOutput(FOLLOWER_OUT, "Envelope follower");
		configOutput(CV_MIX_OUT, "Voltage processor sum");
		configOutput(LAG_OUT, "Lag");
		configOutput(SWITCH_OUT, "Electronic switch common output (selects A or B)");
		configOutput(CV_SECOND_OUT, "Second inverter");
		configOutput(SWITCH_A_OUT, "Electronic switch A output");
		configOutput(SWITCH_B_OUT, "Electronic switch B output");
		configOutput(MULT_1_OUT, "Multiple copy 1");
		configOutput(MULT_2_OUT, "Multiple copy 2");
		configOutput(MULT_3_OUT, "Multiple copy 3");
		configOutput(OUTPUT_MIX_OUT, "Output mixer, before pan and reverb");
		configOutput(PHONES_OUT, "Stereo output (left on channel 1, right on channel 2)");
		configOutput(KEY_PITCH_OUT, "Keyboard pitch with portamento");
		configOutput(UPPER_PITCH_OUT, "Upper voice pitch");
		configOutput(KEY_GATE_OUT, "Keyboard gate");
		configOutput(KEY_TRIGGER_OUT, "Keyboard trigger");
		configOutput(LFO_SINE_OUT, "Keyboard LFO sine");
		configOutput(LFO_PULSE_OUT, "Keyboard LFO pulse");
		configOutput(LFO_DELAYED_OUT, "Keyboard LFO delayed sine");

		configBypass(DRY_IN, LEFT_OUT);
		configBypass(DRY_IN, RIGHT_OUT);
		voice.seed(random::u32());
		voice.setSampleRate(48000.f);
	}

	void fromJson(json_t* root) override {
		const char* version = json_string_value(json_object_get(root, "version"));
		classicRouting.store(!(version && std::string(version) == "2.0.0"), std::memory_order_relaxed);
		Module::fromJson(root);
	}

	json_t* dataToJson() override {
		json_t* data = json_object();
		json_object_set_new(data, "panelSkin", json_integer(static_cast<int>(skin)));
		json_object_set_new(data, "classicRouting", json_boolean(classicRouting.load(std::memory_order_relaxed)));
		return data;
	}

	void dataFromJson(json_t* data) override {
		json_t* panel = json_object_get(data, "panelSkin");
		const auto value = json_integer_value(panel);
		if (json_is_integer(panel) && value >= 0 && value <= static_cast<int>(perry::PanelSkin::Blue)) {
			skin = static_cast<perry::PanelSkin>(value);
		}
		json_t* routing = json_object_get(data, "classicRouting");
		if (json_is_boolean(routing)) {
			classicRouting.store(json_is_true(routing), std::memory_order_relaxed);
		}
	}

	void configPercent(int id, float minimum, float maximum, float initial, const std::string& name) {
		configParam(id, minimum, maximum, initial, name, "%", 0.f, 100.f);
	}

	void configTime(int id, float initial, const std::string& name) {
		configParam(id, 0.f, 1.f, initial, name, " s", 10000.f, .002f);
	}

	void onSampleRateChange(const SampleRateChangeEvent& event) override {
		voice.setSampleRate(event.sampleRate);
	}

	perry::Signal read(int id) {
		perry::Signal signal;
		signal.patched = inputs[id].isConnected();
		signal.voltage = inputs[id].getVoltage();
		return signal;
	}

	void process(const ProcessArgs& args) override {
		perry::Inputs signal;
		controls.classic = classicRouting.load(std::memory_order_relaxed);
		for (std::size_t i = 0; i < perry::oscillatorCount; ++i) {
			const int p = VCO_PARAM + 3 * i;
			controls.vco[i].tune = params[p].getValue();
			controls.vco[i].fm = params[p + 1].getValue();
			controls.vco[i].width = params[p + 2].getValue();
			signal.pitch[i] = read(VCO_IN + 2 * i);
			signal.fm[i] = read(VCO_IN + 2 * i + 1);
			const int extra = VCO_EXT_PARAM + 5 * i;
			controls.vco[i].range = params[extra].getValue();
			controls.vco[i].low = params[extra + 1].getValue() > .5f;
			controls.vco[i].fm2 = params[extra + 2].getValue();
			controls.vco[i].fm3 = params[extra + 3].getValue();
			controls.vco[i].pwm = params[extra + 4].getValue();
			const int port = VCO_EXT_IN + 3 * i;
			signal.fm2[i] = read(port);
			signal.fm3[i] = read(port + 1);
			signal.pwm[i] = read(port + 2);
		}
		for (std::size_t i = 0; i < perry::mixerChannelCount; ++i) {
			controls.mixer[i] = params[MIX_LEVEL + i].getValue();
			signal.mixer[i] = read(MIX_IN + i);
		}
		controls.cutoff = params[CUTOFF].getValue();
		controls.resonance = params[RESONANCE].getValue();
		controls.filterCv = params[FILTER_CV].getValue();
		controls.cascade = params[FILTER_MODE].getValue() > .5f;
		controls.noiseColor = params[NOISE_COLOR].getValue();
		controls.clockRate = params[CLOCK_RATE].getValue();
		controls.arAttack = params[AR_ATTACK].getValue();
		controls.arRelease = params[AR_RELEASE].getValue();
		controls.attack = params[ATTACK].getValue();
		controls.decay = params[DECAY].getValue();
		controls.sustain = params[SUSTAIN].getValue();
		controls.release = params[RELEASE].getValue();
		controls.bias = params[VCA_BIAS].getValue();
		controls.envelopeAmount = params[VCA_ENVELOPE].getValue();
		controls.vcaCv = params[VCA_CV].getValue();
		controls.filterMix = params[FILTER_MIX].getValue();
		controls.springMix = params[SPRING_MIX].getValue();
		controls.volume = params[VOLUME].getValue();
		controls.preampGain = params[PREAMP_GAIN].getValue();
		controls.followerSpeed = params[FOLLOWER_SPEED].getValue();
		controls.cvA = params[CV_A].getValue();
		controls.cvB = params[CV_B].getValue();
		controls.lag = params[LAG].getValue();
		controls.vco[1].sync = params[SYNC_2].getValue() > .5f;
		controls.vco[2].sync = params[SYNC_3].getValue() > .5f;
		controls.cutoffFine = params[CUTOFF_FINE].getValue();
		controls.filterKey = params[KEY_TRACK].getValue();
		controls.filterVco = params[FILTER_VCO].getValue();
		controls.adsrTime = std::exp2(params[ADSR_TIME].getValue() - 1.f);
		controls.arTime = std::exp2(params[AR_TIME].getValue() - 1.f);
		controls.manualGate = params[MANUAL_GATE].getValue() > .5f;
		controls.arClock = params[AR_CLOCK].getValue() > .5f;
		controls.vcaAudio = params[VCA_AUDIO].getValue();
		controls.vcaRing = params[VCA_RING].getValue();
		controls.vcaAr = params[VCA_AR].getValue();
		controls.outputVca = params[OUTPUT_VCA].getValue();
		controls.pan = params[PAN].getValue();
		controls.reverbBalance = params[REVERB_BALANCE].getValue();
		controls.preampRange = std::lround(params[PREAMP_RANGE].getValue());
		controls.followerLevel = params[FOLLOWER_LEVEL].getValue();
		controls.ringA = params[RING_A_LEVEL].getValue();
		controls.ringB = params[RING_B_LEVEL].getValue();
		controls.ringAc = params[RING_AC].getValue() > .5f;
		controls.noiseLevel = params[NOISE_LEVEL].getValue();
		controls.sampleLevel = params[SAMPLE_LEVEL].getValue();
		controls.cvBias = params[CV_BIAS].getValue();
		controls.glide = params[GLIDE].getValue() > .5f;
		controls.glideMomentary = params[GLIDE_MOMENTARY].getValue() > .5f;
		controls.duo = params[DUO].getValue() > .5f;
		controls.multiTrigger = params[MULTI_TRIGGER].getValue() > .5f;
		controls.noteRepeat = std::lround(params[NOTE_REPEAT].getValue());
		controls.glideTime = params[GLIDE_TIME].getValue();
		controls.lfoRate = params[LFO_RATE].getValue();
		controls.vibratoDelay = params[VIBRATO_DELAY].getValue();
		controls.vibratoDepth = params[VIBRATO_DEPTH].getValue();

		signal.filterAudio = read(FILTER_IN);
		signal.cutoff = read(CUTOFF_IN);
		signal.resonance = read(RESONANCE_IN);
		signal.ringA = read(RING_A_IN);
		signal.ringB = read(RING_B_IN);
		signal.sample = read(SAMPLE_IN);
		signal.clock = read(CLOCK_IN);
		signal.gate = read(GATE_IN);
		signal.retrigger = read(RETRIGGER_IN);
		signal.arGate = read(AR_GATE_IN);
		signal.vcaAudio = read(VCA_IN);
		signal.vcaEnvelope = read(ENVELOPE_IN);
		signal.vcaCv = read(VCA_CV_IN);
		signal.dry = read(DRY_IN);
		signal.preamp = read(PREAMP_IN);
		signal.cvA = read(CV_A_IN);
		signal.cvB = read(CV_B_IN);
		signal.lag = read(LAG_IN);
		signal.switchA = read(SWITCH_A_IN);
		signal.switchB = read(SWITCH_B_IN);
		signal.switchClock = read(SWITCH_CLOCK_IN);
		signal.filterKey = read(FILTER_KEY_IN);
		signal.filterVco = read(FILTER_VCO_IN);
		signal.vcaRing = read(VCA_RING_IN);
		signal.vcaAr = read(VCA_AR_IN);
		signal.outputVca = read(OUTPUT_VCA_IN);
		signal.outputFilter = read(OUTPUT_FILTER_IN);
		signal.leftReturn = read(LEFT_RETURN_IN);
		signal.rightReturn = read(RIGHT_RETURN_IN);
		signal.follower = read(FOLLOWER_IN);
		signal.cvOne = read(CV_ONE_IN);
		signal.cvThree = read(CV_THREE_IN);
		signal.cvFive = read(CV_FIVE_IN);
		signal.cvSix = read(CV_SIX_IN);
		signal.multiple = read(MULTIPLE_IN);
		signal.switchCommon = read(SWITCH_COMMON_IN);
		signal.keyPitch = read(KEY_PITCH_IN);
		signal.upperPitch = read(UPPER_PITCH_IN);
		signal.keyGate = read(KEY_GATE_IN);
		signal.keyTrigger = read(KEY_TRIGGER_IN);
		signal.vibrato = read(VIBRATO_IN);

		voice.step(controls, signal, args.sampleTime);
		const perry::Outputs& out = voice.out;
		for (std::size_t i = 0; i < perry::oscillatorCount; ++i) {
			for (std::size_t wave = 0; wave < perry::waveformCount; ++wave) {
				outputs[VCO_OUT + perry::waveformCount * i + wave].setVoltage(out.vco[i][wave]);
			}
		}
		outputs[MIX_OUT].setVoltage(out.mixer);
		outputs[FILTER_OUT].setVoltage(out.filter);
		outputs[NOISE_OUT].setVoltage(out.noise);
		outputs[RING_OUT].setVoltage(out.ring);
		outputs[HOLD_OUT].setVoltage(out.hold);
		outputs[CLOCK_OUT].setVoltage(out.clock);
		outputs[AR_OUT].setVoltage(out.ar);
		outputs[ADSR_OUT].setVoltage(out.adsr);
		outputs[VCA_OUT].setVoltage(out.vca);
		outputs[WET_OUT].setVoltage(out.wet);
		outputs[LEFT_OUT].setVoltage(out.left);
		outputs[RIGHT_OUT].setVoltage(out.right);
		outputs[PREAMP_OUT].setVoltage(out.preamp);
		outputs[FOLLOWER_OUT].setVoltage(out.follower);
		outputs[CV_MIX_OUT].setVoltage(out.cvMix);
		outputs[LAG_OUT].setVoltage(out.lag);
		outputs[SWITCH_OUT].setVoltage(out.switched);
		outputs[CV_SECOND_OUT].setVoltage(out.cvSecond);
		outputs[SWITCH_A_OUT].setVoltage(out.switchA);
		outputs[SWITCH_B_OUT].setVoltage(out.switchB);
		const int multChannels = std::max(1, inputs[MULTIPLE_IN].getChannels());
		for (int port = MULT_1_OUT; port <= MULT_3_OUT; ++port) {
			outputs[port].setChannels(multChannels);
			outputs[port].setVoltage(out.multiple);
			for (int channel = 1; channel < multChannels; ++channel) {
				outputs[port].setVoltage(inputs[MULTIPLE_IN].getVoltage(channel), channel);
			}
		}
		outputs[OUTPUT_MIX_OUT].setVoltage(out.outputMix);
		outputs[KEY_PITCH_OUT].setVoltage(out.keyPitch);
		outputs[UPPER_PITCH_OUT].setVoltage(out.upperPitch);
		outputs[KEY_GATE_OUT].setVoltage(out.keyGate);
		outputs[KEY_TRIGGER_OUT].setVoltage(out.keyTrigger);
		outputs[LFO_SINE_OUT].setVoltage(out.lfoSine);
		outputs[LFO_PULSE_OUT].setVoltage(out.lfoPulse);
		outputs[LFO_DELAYED_OUT].setVoltage(out.lfoDelayed);
		outputs[PHONES_OUT].setChannels(2);
		outputs[PHONES_OUT].setVoltage(out.left, 0);
		outputs[PHONES_OUT].setVoltage(out.right, 1);

		lights[SIGNAL_LIGHT].setSmoothBrightness(std::min(1.f, std::abs(out.left) / 4.f), args.sampleTime);
	}
};

#include "PanelLayout.hpp"

} // namespace

void init(Plugin* plugin) {
	plugin->addModel(createModel<Perry2600, Perry2600Widget>("Perry2600"));
}
