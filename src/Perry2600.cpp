#include <rack.hpp>

#include "Voice.hpp"

using namespace rack;

namespace {

Plugin* pluginInstance;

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
		NUM_INPUTS
	};
	enum OutputId {
		VCO_OUT,
		MIX_OUT = VCO_OUT + perry::waveformCount * perry::oscillatorCount,
		FILTER_OUT, NOISE_OUT, RING_OUT, HOLD_OUT, CLOCK_OUT,
		AR_OUT, ADSR_OUT, VCA_OUT, WET_OUT, LEFT_OUT, RIGHT_OUT,
		PREAMP_OUT, FOLLOWER_OUT, CV_MIX_OUT, LAG_OUT, SWITCH_OUT,
		NUM_OUTPUTS
	};
	enum LightId { SIGNAL_LIGHT, NUM_LIGHTS };

	perry::Voice voice;
	perry::Controls controls;

	Perry2600() {
		config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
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
		}
		const std::array<std::string, perry::mixerChannelCount> sources{
			"Oscillator 1 saw", "Oscillator 2 pulse", "Oscillator 3 triangle", "Noise", "Ring modulator", "Preamp"
		};
		for (std::size_t i = 0; i < sources.size(); ++i) {
			configPercent(MIX_LEVEL + i, 0.f, 1.f, controls.mixer[i], sources[i] + " mixer level");
			configInput(MIX_IN + i, sources[i] + " mixer channel override");
		}
		configParam(CUTOFF, 0.f, 1.f, controls.cutoff, "Filter cutoff", " Hz", 1024.f, 20.f);
		configPercent(RESONANCE, 0.f, 1.f, controls.resonance, "Filter resonance");
		configPercent(FILTER_CV, -1.f, 1.f, controls.filterCv, "Cutoff CV amount");
		configSwitch(FILTER_MODE, 0.f, 1.f, 0.f, "Filter mode", {"Ladder", "Cascade"});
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
		configParam(PREAMP_GAIN, 0.f, 1.f, controls.preampGain, "Preamp gain", "x", 64.f, 1.f);
		configParam(FOLLOWER_SPEED, 0.f, 1.f, controls.followerSpeed, "Envelope follower speed", " Hz", 128.f, 2.f);
		configPercent(CV_A, -1.f, 1.f, controls.cvA, "Voltage processor A amount");
		configPercent(CV_B, -1.f, 1.f, controls.cvB, "Voltage processor B amount");
		configTime(LAG, controls.lag, "Lag time constant");

		configInput(FILTER_IN, "Filter audio override");
		configInput(CUTOFF_IN, "Filter cutoff CV (1 V/oct at full amount)");
		configInput(RESONANCE_IN, "Filter resonance CV");
		configInput(RING_A_IN, "Ring modulator A (oscillator 1 sine normal)");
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
		configInput(LAG_IN, "Lag input (voltage processor sum normal)");
		configInput(SWITCH_A_IN, "Electronic switch A");
		configInput(SWITCH_B_IN, "Electronic switch B");
		configInput(SWITCH_CLOCK_IN, "Electronic switch clock override");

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
		configOutput(SWITCH_OUT, "Electronic switch");

		configBypass(DRY_IN, LEFT_OUT);
		configBypass(DRY_IN, RIGHT_OUT);
		voice.seed(random::u32());
		voice.setSampleRate(48000.f);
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
		for (std::size_t i = 0; i < perry::oscillatorCount; ++i) {
			const int p = VCO_PARAM + 3 * i;
			controls.vco[i].tune = params[p].getValue();
			controls.vco[i].fm = params[p + 1].getValue();
			controls.vco[i].width = params[p + 2].getValue();
			signal.pitch[i] = read(VCO_IN + 2 * i);
			signal.fm[i] = read(VCO_IN + 2 * i + 1);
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

		lights[SIGNAL_LIGHT].setSmoothBrightness(std::min(1.f, std::abs(out.left) / 4.f), args.sampleTime);
	}
};

struct Perry2600Widget : ModuleWidget {
	explicit Perry2600Widget(Perry2600* module) {
		using IDs = Perry2600;
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Perry2600.svg")));

		for (float x : {3.6f, 453.6f}) {
			for (float y : {3.5f, 125.f}) {
				addChild(createWidgetCentered<ScrewSilver>(mm2px(Vec(x, y))));
			}
		}

		for (std::size_t i = 0; i < perry::oscillatorCount; ++i) {
			const float x = 8.f + 58.f * i;
			const int p = IDs::VCO_PARAM + 3 * i;
			knob(x + 10.f, 34.f, p, true);
			knob(x + 27.f, 34.f, p + 1);
			knob(x + 44.f, 34.f, p + 2);
			in(x + 5.f, 58.f, IDs::VCO_IN + 2 * i);
			in(x + 14.f, 58.f, IDs::VCO_IN + 2 * i + 1);
			for (std::size_t wave = 0; wave < perry::waveformCount; ++wave) {
				out(x + 23.f + 9.f * wave, 58.f, IDs::VCO_OUT + perry::waveformCount * i + wave);
			}
		}
		for (std::size_t i = 0; i < perry::mixerChannelCount; ++i) {
			const float x = 190.f + 12.f * i;
			knob(x, 34.f, IDs::MIX_LEVEL + i);
			in(x, 53.f, IDs::MIX_IN + i);
		}
		out(250.f, 65.5f, IDs::MIX_OUT);

		knob(276.f, 34.f, IDs::CUTOFF, true);
		knob(299.f, 34.f, IDs::RESONANCE);
		knob(322.f, 34.f, IDs::FILTER_CV);
		addParam(createParamCentered<CKSS>(mm2px(Vec(345.f, 34.f)), module, IDs::FILTER_MODE));
		in(273.f, 57.f, IDs::FILTER_IN);
		in(296.f, 57.f, IDs::CUTOFF_IN);
		in(320.f, 57.f, IDs::RESONANCE_IN);
		out(345.f, 57.f, IDs::FILTER_OUT);

		knob(373.f, 34.f, IDs::PREAMP_GAIN);
		knob(392.f, 34.f, IDs::FOLLOWER_SPEED);
		in(372.f, 57.f, IDs::PREAMP_IN);
		out(384.f, 57.f, IDs::PREAMP_OUT);
		out(396.f, 57.f, IDs::FOLLOWER_OUT);
		in(410.f, 57.f, IDs::SWITCH_A_IN);
		in(421.f, 57.f, IDs::SWITCH_B_IN);
		in(432.f, 57.f, IDs::SWITCH_CLOCK_IN);
		out(443.f, 57.f, IDs::SWITCH_OUT);

		knob(17.f, 91.f, IDs::NOISE_COLOR);
		out(17.f, 110.f, IDs::NOISE_OUT);
		in(37.f, 110.f, IDs::RING_A_IN);
		in(48.f, 110.f, IDs::RING_B_IN);
		out(59.f, 110.f, IDs::RING_OUT);
		knob(91.f, 91.f, IDs::CLOCK_RATE);
		out(104.f, 91.f, IDs::CLOCK_OUT);
		in(79.f, 110.f, IDs::SAMPLE_IN);
		in(91.f, 110.f, IDs::CLOCK_IN);
		out(103.f, 110.f, IDs::HOLD_OUT);

		knob(128.f, 91.f, IDs::AR_ATTACK);
		knob(141.f, 91.f, IDs::AR_RELEASE);
		knob(154.f, 91.f, IDs::ATTACK);
		knob(167.f, 91.f, IDs::DECAY);
		knob(181.f, 91.f, IDs::SUSTAIN);
		knob(195.f, 91.f, IDs::RELEASE);
		in(128.f, 110.f, IDs::GATE_IN);
		in(141.f, 110.f, IDs::RETRIGGER_IN);
		in(155.f, 110.f, IDs::AR_GATE_IN);
		out(172.f, 110.f, IDs::AR_OUT);
		out(194.f, 110.f, IDs::ADSR_OUT);

		knob(220.f, 91.f, IDs::VCA_BIAS);
		knob(238.f, 91.f, IDs::VCA_ENVELOPE);
		knob(255.f, 91.f, IDs::VCA_CV);
		in(217.f, 110.f, IDs::VCA_IN);
		in(231.f, 110.f, IDs::ENVELOPE_IN);
		in(245.f, 110.f, IDs::VCA_CV_IN);
		out(259.f, 110.f, IDs::VCA_OUT);

		knob(283.f, 91.f, IDs::FILTER_MIX);
		knob(307.f, 91.f, IDs::SPRING_MIX);
		knob(333.f, 91.f, IDs::VOLUME, true);
		addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(350.f, 91.f)), module, IDs::SIGNAL_LIGHT));
		in(280.f, 110.f, IDs::DRY_IN);
		out(304.f, 110.f, IDs::WET_OUT);
		out(327.f, 110.f, IDs::LEFT_OUT);
		out(346.f, 110.f, IDs::RIGHT_OUT);

		knob(380.f, 91.f, IDs::CV_A);
		knob(402.f, 91.f, IDs::CV_B);
		knob(428.f, 91.f, IDs::LAG);
		in(371.f, 110.f, IDs::CV_A_IN);
		in(386.f, 110.f, IDs::CV_B_IN);
		out(404.f, 110.f, IDs::CV_MIX_OUT);
		in(426.f, 110.f, IDs::LAG_IN);
		out(443.f, 110.f, IDs::LAG_OUT);
	}

	void knob(float x, float y, int id, bool large = false) {
		const auto position = mm2px(Vec(x, y));
		if (large) {
			addParam(createParamCentered<RoundBlackKnob>(position, module, id));
		} else {
			addParam(createParamCentered<RoundSmallBlackKnob>(position, module, id));
		}
	}

	void in(float x, float y, int id) {
		addInput(createInputCentered<DarkPJ301MPort>(mm2px(Vec(x, y)), module, id));
	}

	void out(float x, float y, int id) {
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(x, y)), module, id));
	}
};

} // namespace

void init(Plugin* plugin) {
	pluginInstance = plugin;
	plugin->addModel(createModel<Perry2600, Perry2600Widget>("Perry2600"));
}
