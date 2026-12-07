#include "../src/Voice.hpp"

#include <cassert>
#include <iostream>
#include <memory>

namespace {

constexpr float sampleTime = 1.f / 48000.f;

perry::Signal patched(float voltage) {
	perry::Signal signal;
	signal.voltage = voltage;
	signal.patched = true;
	return signal;
}

bool near(float actual, float expected, float tolerance = .001f) {
	return std::abs(actual - expected) < tolerance;
}

void keyboardPitch() {
	auto voice = std::unique_ptr<perry::Voice>(new perry::Voice);
	voice->setSampleRate(48000.f);
	perry::Controls controls;
	perry::Inputs inputs;
	inputs.pitch[0] = patched(1.f);
	inputs.pitch[2] = patched(0.f);
	std::array<float, 3> previous{};
	std::array<int, 3> rising{};
	for (int n = 0; n < 48000; ++n) {
		voice->step(controls, inputs, sampleTime);
		for (std::size_t i = 0; i < rising.size(); ++i) {
			const float sine = voice->out.vco[i][perry::Sine];
			if (previous[i] < 0.f && sine >= 0.f) {
				++rising[i];
			}
			previous[i] = sine;
		}
	}
	assert(rising[0] >= 522 && rising[0] <= 524);
	assert(rising[1] == rising[0]);
	assert(rising[2] >= 260 && rising[2] <= 262);
}

void normalsAndEnvelopes() {
	auto voice = std::unique_ptr<perry::Voice>(new perry::Voice);
	voice->setSampleRate(48000.f);
	perry::Controls controls;
	perry::Inputs inputs;
	controls.cutoff = 1.f;
	controls.attack = controls.decay = controls.release = 0.f;
	controls.arAttack = controls.arRelease = 0.f;
	voice->step(controls, inputs, sampleTime);
	assert(near(voice->out.mixer, controls.mixer[0] * voice->out.vco[0][perry::Saw]));
	assert(near(voice->out.vca, 0.f));
	assert(near(voice->out.left, 0.f));

	inputs.gate = patched(10.f);
	for (int n = 0; n < 300; ++n) {
		voice->step(controls, inputs, sampleTime);
	}
	assert(near(voice->out.adsr, 10.f * controls.sustain));
	assert(near(voice->out.ar, 10.f));
	assert(near(voice->out.vca, voice->out.filter * controls.sustain));
	assert(near(voice->out.left, voice->out.vca * controls.volume));

	inputs.retrigger = patched(10.f);
	voice->step(controls, inputs, sampleTime);
	assert(voice->out.adsr > 10.f * controls.sustain);
	inputs.arGate = patched(0.f);
	inputs.vcaEnvelope = patched(0.f);
	inputs.mixer[0] = patched(0.f);
	for (int n = 0; n < 300; ++n) {
		voice->step(controls, inputs, sampleTime);
	}
	assert(near(voice->out.ar, 0.f));
	assert(near(voice->out.adsr, 10.f * controls.sustain));
	assert(near(voice->out.vca, 0.f));
	assert(near(voice->out.mixer, 0.f));

	inputs.gate = patched(0.f);
	for (int n = 0; n < 300; ++n) {
		voice->step(controls, inputs, sampleTime);
	}
	assert(near(voice->out.adsr, 0.f));
}

void sampleHoldAndSwitch() {
	auto voice = std::unique_ptr<perry::Voice>(new perry::Voice);
	voice->setSampleRate(48000.f);
	perry::Controls controls;
	perry::Inputs inputs;
	inputs.sample = patched(2.f);
	inputs.clock = patched(0.f);
	inputs.switchClock = inputs.clock;
	inputs.switchA = patched(-3.f);
	inputs.switchB = patched(4.f);
	voice->step(controls, inputs, sampleTime);
	assert(near(voice->out.hold, 0.f));
	assert(near(voice->out.switched, -3.f));
	inputs.switchClock = inputs.clock = patched(5.f);
	voice->step(controls, inputs, sampleTime);
	assert(near(voice->out.hold, 2.f));
	assert(near(voice->out.switched, 4.f));
	inputs.sample = patched(-2.f);
	voice->step(controls, inputs, sampleTime);
	assert(near(voice->out.hold, 2.f));
	inputs.switchClock = inputs.clock = patched(0.f);
	voice->step(controls, inputs, sampleTime);
	inputs.switchClock = inputs.clock = patched(5.f);
	voice->step(controls, inputs, sampleTime);
	assert(near(voice->out.hold, -2.f));
	assert(near(voice->out.switched, -3.f));
}

float filterEnergy(float frequency, bool cascade) {
	perry::Filter filter;
	float energy = 0.f;
	for (int n = 0; n < 4800; ++n) {
		const float voltage = 2.f * std::sin(2.f * perry::pi * frequency * n * sampleTime);
		const float output = filter.step(voltage, 400.f, .2f, cascade, sampleTime);
		if (n >= 2400) {
			energy += output * output;
		}
	}
	return energy;
}

void filters() {
	const float ladderLow = filterEnergy(100.f, false);
	const float cascadeLow = filterEnergy(100.f, true);
	assert(ladderLow > 500.f);
	assert(cascadeLow > 500.f);
	assert(filterEnergy(4000.f, false) < ladderLow * .001f);
	assert(filterEnergy(4000.f, true) < cascadeLow * .001f);
	assert(std::abs(filterEnergy(400.f, false) - filterEnergy(400.f, true)) > 20.f);
}

void utilityAndOutput() {
	auto voice = std::unique_ptr<perry::Voice>(new perry::Voice);
	voice->setSampleRate(48000.f);
	perry::Controls controls;
	perry::Inputs inputs;
	controls.preampGain = 1.f / 6.f;
	inputs.preamp = patched(1.5f);
	inputs.ringA = patched(2.f);
	inputs.ringB = patched(-2.5f);
	inputs.cvA = patched(4.f);
	inputs.cvB = patched(1.f);
	inputs.dry = patched(3.f);
	voice->step(controls, inputs, sampleTime);
	assert(near(voice->out.preamp, 3.f));
	assert(near(voice->out.ring, -1.f));
	assert(near(voice->out.cvMix, 3.f));
	assert(voice->out.lag > 0.f && voice->out.lag < .1f);
	assert(near(voice->out.left, 3.f * controls.volume));
	assert(near(voice->out.right, voice->out.left));

	inputs.dry = patched(0.f);
	float tail = 0.f;
	float stereo = 0.f;
	for (int n = 0; n < 12000; ++n) {
		voice->step(controls, inputs, sampleTime);
		tail += std::abs(voice->out.wet);
		stereo += std::abs(voice->out.left - voice->out.right);
	}
	assert(tail > .1f && stereo > .1f);
	assert(near(voice->out.follower, 3.f));
	assert(near(voice->out.lag, 3.f));
}

void classicKeyboardAndMixers() {
	auto voice = std::unique_ptr<perry::Voice>(new perry::Voice);
	voice->setSampleRate(48000.f);
	perry::Controls controls;
	controls.classic = true;
	controls.glide = true;
	controls.glideTime = 0.f;
	controls.duo = true;
	controls.multiTrigger = true;
	controls.attack = 0.f;
	perry::Inputs inputs;
	inputs.keyPitch = patched(1.f);
	inputs.upperPitch = patched(2.f);
	inputs.keyGate = patched(10.f);
	inputs.leftReturn = patched(0.f);
	inputs.outputVca = patched(3.f);
	controls.pan = 1.f;

	voice->step(controls, inputs, sampleTime);
	assert(voice->out.keyPitch > 0.f && voice->out.keyPitch < .1f);
	assert(near(voice->out.upperPitch, 2.f));
	assert(near(voice->out.keyGate, 10.f));
	assert(near(voice->out.keyTrigger, 10.f));
	assert(voice->out.adsr > 0.f);
	assert(near(voice->out.mixer, controls.mixer[0] * voice->out.vco[0][perry::Pulse]));
	assert(near(voice->out.outputMix, 3.f));
	assert(near(voice->out.left, 0.f));
	assert(near(voice->out.right, 3.f * controls.volume));

	for (int n = 0; n < 1000; ++n) {
		voice->step(controls, inputs, sampleTime);
	}
	assert(near(voice->out.keyPitch, 1.f));
	assert(near(voice->out.keyTrigger, 0.f));
	inputs.keyTrigger = patched(10.f);
	voice->step(controls, inputs, sampleTime);
	assert(near(voice->out.keyTrigger, 10.f));
}

void classicUtilities() {
	auto voice = std::unique_ptr<perry::Voice>(new perry::Voice);
	voice->setSampleRate(48000.f);
	perry::Controls controls;
	controls.classic = true;
	controls.cvA = .5f;
	controls.cvB = .25f;
	controls.cvBias = .1f;
	controls.sampleLevel = .5f;
	controls.arClock = true;
	controls.arAttack = 0.f;
	perry::Inputs inputs;
	inputs.cvOne = patched(1.f);
	inputs.cvThree = patched(2.f);
	inputs.keyPitch = patched(2.f);
	inputs.cvFive = patched(2.f);
	inputs.follower = patched(4.f);
	inputs.multiple = patched(-4.f);
	inputs.sample = patched(-4.f);
	inputs.clock = patched(0.f);
	inputs.switchClock = patched(0.f);
	inputs.switchCommon = patched(3.f);

	voice->step(controls, inputs, sampleTime);
	assert(near(voice->out.cvMix, 1.5f));
	assert(near(voice->out.cvSecond, -3.f));
	assert(near(voice->out.multiple, -4.f));
	assert(near(voice->out.switchA, 3.f));
	assert(near(voice->out.switchB, 0.f));
	assert(near(voice->out.hold, 0.f));

	inputs.clock = inputs.switchClock = patched(10.f);
	voice->step(controls, inputs, sampleTime);
	assert(near(voice->out.hold, -2.f));
	assert(near(voice->out.switchA, 0.f));
	assert(near(voice->out.switchB, 3.f));
	assert(voice->out.ar > 0.f);
	assert(near(voice->out.adsr, 0.f));

	for (int n = 0; n < 48000; ++n) {
		voice->step(controls, inputs, sampleTime);
	}
	assert(near(voice->out.follower, 4.f));
	assert(near(voice->out.lag, 4.f));
}

void oscillatorResetAndLowRange() {
	perry::Oscillator oscillator;
	const auto beforeReset = oscillator.step(0.f, .4f, sampleTime);
	oscillator.step(0.f, .4f, sampleTime);
	const auto afterReset = oscillator.step(0.f, .4f, sampleTime, true);
	assert(near(beforeReset[perry::Sine], afterReset[perry::Sine]));
	int wraps = 0;
	for (int n = 0; n < 48000; ++n) {
		oscillator.step(0.f, .4f, sampleTime, false, 4.f);
		wraps += oscillator.didWrap() ? 1 : 0;
	}
	assert(wraps >= 3 && wraps <= 4);
}

void sampleRateExtremes() {
	auto voice = std::unique_ptr<perry::Voice>(new perry::Voice);
	perry::Controls controls;
	controls.cutoff = 1.f;
	controls.filterCv = 1.f;
	controls.resonance = 1.f;
	controls.bias = 1.f;
	perry::Inputs inputs;
	inputs.cutoff = patched(10.f);
	inputs.filterAudio = patched(10.f);
	for (float rate : {8000.f, 44100.f, 192000.f, 768000.f}) {
		voice->setSampleRate(rate);
		for (int n = 0; n < 4000; ++n) {
			controls.cascade = n % 2 != 0;
			voice->step(controls, inputs, 1.f / rate);
			assert(std::isfinite(voice->out.filter));
			assert(std::isfinite(voice->out.left));
			assert(std::abs(voice->out.filter) <= 10.f);
			assert(std::abs(voice->out.left) <= 10.f);
		}
	}
}

} // namespace

int main() {
	keyboardPitch();
	normalsAndEnvelopes();
	sampleHoldAndSwitch();
	filters();
	utilityAndOutput();
	classicKeyboardAndMixers();
	classicUtilities();
	oscillatorResetAndLowRange();
	sampleRateExtremes();
	std::cout << "Perry 2600 DSP checks passed\n";
}
