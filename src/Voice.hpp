#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace perry {

constexpr float pi = 3.14159265358979323846f;
constexpr float middleC = 261.6255653f;
constexpr std::size_t oscillatorCount = 3;
constexpr std::size_t mixerChannelCount = 6;
constexpr std::size_t waveformCount = 4;

inline float limitVoltage(float value) {
	return std::max(-10.f, std::min(value, 10.f));
}

inline float timeSeconds(float control) {
	return .002f * std::pow(10000.f, control);
}

inline float smoothing(float frequency, float sampleTime) {
	return -std::expm1(-2.f * pi * frequency * sampleTime);
}

struct Signal {
	float voltage = 0.f;
	bool patched = false;

	float orNormal(float normal = 0.f) const {
		return patched ? voltage : normal;
	}
};

struct Gate {
	bool high = false;

	bool step(float voltage) {
		const bool wasHigh = high;
		if (high) {
			high = voltage > .1f;
		} else {
			high = voltage >= 1.f;
		}
		return high && !wasHigh;
	}
};

enum Waveform { Sine, Triangle, Saw, Pulse };

class Oscillator {
	float phase;

	static float polyBlep(float phase, float increment) {
		if (phase < increment) {
			const float t = phase / increment;
			return t + t - t * t - 1.f;
		}
		if (phase > 1.f - increment) {
			const float t = (phase - 1.f) / increment;
			return t * t + t + t + 1.f;
		}
		return 0.f;
	}

public:
	explicit Oscillator(float initialPhase = 0.f) : phase(initialPhase) {}

	std::array<float, waveformCount> step(float pitch, float width, float sampleTime) {
		const float frequency = middleC * std::exp2(std::max(-16.f, std::min(pitch, 16.f)));
		const float increment = std::min(frequency * sampleTime, .45f);
		width = std::max(.05f, std::min(width, .95f));
		float fallingPhase = phase - width;
		if (fallingPhase < 0.f) {
			fallingPhase += 1.f;
		}
		const float risingEdge = polyBlep(phase, increment);
		const float sine = std::sin(2.f * pi * phase);
		const float triangle = 1.f - 4.f * std::abs(phase - .5f);
		const float saw = 2.f * phase - 1.f - risingEdge;
		const float pulse = (phase < width ? 1.f : -1.f) + risingEdge - polyBlep(fallingPhase, increment);
		phase += increment;
		if (phase >= 1.f) {
			phase -= 1.f;
		}
		return {5.f * sine, 5.f * triangle, 5.f * saw, 5.f * pulse};
	}
};

class Noise {
	std::uint32_t state = 1;
	float low = 0.f;

public:
	void seed(std::uint32_t value) {
		state = value == 0 ? 1 : value;
	}

	float step(float color, float sampleTime) {
		state ^= state << 13;
		state ^= state >> 17;
		state ^= state << 5;
		const float white = 10.f * (float(state >> 8) / 16777216.f) - 5.f;
		const float cutoff = 80.f * std::exp2(color * 8.f);
		low += smoothing(cutoff, sampleTime) * (white - low);
		return color * white + (1.f - color) * low;
	}
};

class Envelope {
	enum Stage { Idle, Attack, Decay, Sustain, Release };
	Stage stage = Idle;
	float level = 0.f;
	float releaseStart = 0.f;

public:
	float step(bool gate, bool start, float attack, float decay, float sustain, float release, float sampleTime) {
		if (gate && start) {
			stage = Attack;
		} else if (!gate && stage != Idle && stage != Release) {
			releaseStart = level;
			stage = Release;
		}

		switch (stage) {
			case Idle:
				break;

			case Attack:
				level = std::min(1.f, level + sampleTime / attack);
				if (level >= 1.f) {
					stage = Decay;
				}
				break;

			case Decay:
				level = std::max(sustain, level - (1.f - sustain) * sampleTime / decay);
				if (level <= sustain) {
					stage = Sustain;
				}
				break;

			case Sustain:
				level = sustain;
				break;

			case Release:
				level = std::max(0.f, level - releaseStart * sampleTime / release);
				if (level <= 0.f) {
					stage = Idle;
				}
				break;
		}
		return level;
	}
};

class Filter {
	std::array<float, 4> ladderState{};
	std::array<float, 4> cascadeState{};

	static float ladder(float input, float g, float resonance, std::array<float, 4>& state) {
		const float feedForward = g / (1.f + g);
		float stateContribution = 0.f;
		for (float stage : state) {
			stateContribution = feedForward * stateContribution + (1.f - feedForward) * stage;
		}
		const float squared = feedForward * feedForward;
		const float feedback = 3.85f * resonance;
		float signal = (input - feedback * stateContribution) / (1.f + feedback * squared * squared);
		for (float& stage : state) {
			const float delta = (signal - stage) * feedForward;
			signal = stage + delta;
			stage = signal + delta;
		}
		return signal;
	}

	static float lowPass(float input, float g, float damping, float& bandState, float& lowState) {
		const float denominator = 1.f + g * (g + damping);
		const float band = (bandState + g * (input - lowState)) / denominator;
		const float low = lowState + g * band;
		bandState = 2.f * band - bandState;
		lowState = 2.f * low - lowState;
		return low;
	}

public:
	float step(float voltage, float cutoff, float resonance, bool cascade, float sampleTime) {
		cutoff = std::min(cutoff, .22f / sampleTime);
		const float g = std::tan(pi * cutoff * sampleTime);
		const float input = std::tanh(voltage * .18f);
		const float ladderOut = ladder(input, g, resonance, ladderState);
		const float first = lowPass(input, g, 1.85f, cascadeState[0], cascadeState[1]);
		const float second = lowPass(first, g, 1.3f - 1.14f * resonance, cascadeState[2], cascadeState[3]);
		return limitVoltage((cascade ? second : ladderOut) / .18f);
	}
};

class Delay {
	std::array<float, 32768> buffer{};
	std::size_t index = 0;
	std::size_t length = 1;

	void advance(float input) {
		buffer[index] = input;
		if (++index == length) {
			index = 0;
		}
	}

public:
	void tune(float seconds, float sampleRate) {
		length = std::max<std::size_t>(1, std::min(buffer.size(), std::size_t(seconds * sampleRate)));
		index %= length;
	}

	float comb(float input, float& damped, float damping, float feedback) {
		const float delayed = buffer[index];
		damped += damping * (delayed - damped);
		advance(input + damped * feedback);
		return delayed;
	}

	float allPass(float input, float feedback) {
		const float delayed = buffer[index];
		const float output = delayed - feedback * input;
		advance(input + feedback * output);
		return output;
	}
};

class Spring {
	std::array<Delay, 3> combs;
	Delay left;
	Delay right;
	std::array<float, 3> damped{};
	float inputLow = 0.f;
	float inputSmoothing = 0.f;
	float damping = 0.f;

public:
	void setSampleRate(float sampleRate) {
		combs[0].tune(.0197f, sampleRate);
		combs[1].tune(.0271f, sampleRate);
		combs[2].tune(.0323f, sampleRate);
		left.tune(.0037f, sampleRate);
		right.tune(.0051f, sampleRate);
		inputSmoothing = smoothing(180.f, 1.f / sampleRate);
		damping = smoothing(4800.f, 1.f / sampleRate);
	}

	std::array<float, 2> step(float input) {
		inputLow += inputSmoothing * (input - inputLow);
		input = (input - inputLow) * .55f;
		const float a = combs[0].comb(input, damped[0], damping, .80f);
		const float b = combs[1].comb(input, damped[1], damping, .76f);
		const float c = combs[2].comb(input, damped[2], damping, .72f);
		return {left.allPass((a + b + c) / 3.f, .62f), right.allPass((a - b + c) / 3.f, .62f)};
	}
};

struct Controls {
	struct Vco {
		float tune = 0.f;
		float fm = 0.f;
		float width = .5f;
	};
	std::array<Vco, oscillatorCount> vco;
	std::array<float, mixerChannelCount> mixer{{.65f, 0.f, 0.f, 0.f, 0.f, 0.f}};
	float cutoff = .73f;
	float resonance = .12f;
	float filterCv = 0.f;
	bool cascade = false;
	float noiseColor = 1.f;
	float clockRate = .35f;
	float arAttack = .23f;
	float arRelease = .42f;
	float attack = .23f;
	float decay = .47f;
	float sustain = .65f;
	float release = .42f;
	float bias = 0.f;
	float envelopeAmount = 1.f;
	float vcaCv = 0.f;
	float filterMix = 0.f;
	float springMix = .18f;
	float volume = .75f;
	float preampGain = 0.f;
	float followerSpeed = .48f;
	float cvA = 1.f;
	float cvB = -1.f;
	float lag = .28f;
};

struct Inputs {
	std::array<Signal, oscillatorCount> pitch;
	std::array<Signal, oscillatorCount> fm;
	std::array<Signal, mixerChannelCount> mixer;
	Signal filterAudio, cutoff, resonance;
	Signal ringA, ringB, sample, clock;
	Signal gate, retrigger, arGate;
	Signal vcaAudio, vcaEnvelope, vcaCv;
	Signal dry, preamp, cvA, cvB, lag, switchA, switchB, switchClock;
};

struct Outputs {
	std::array<std::array<float, waveformCount>, oscillatorCount> vco{};
	float mixer = 0.f, filter = 0.f;
	float noise = 0.f, ring = 0.f, hold = 0.f, clock = 0.f;
	float ar = 0.f, adsr = 0.f, vca = 0.f;
	float wet = 0.f, left = 0.f, right = 0.f;
	float preamp = 0.f, follower = 0.f, cvMix = 0.f, lag = 0.f, switched = 0.f;
};

class Voice {
	std::array<Oscillator, oscillatorCount> oscillators{{Oscillator{}, Oscillator{}, Oscillator{}}};
	Noise noise;
	Filter filter;
	Spring spring;
	Envelope ar, adsr;
	Gate gate, arGate, trigger, sampleClock, switchClock;
	float clockPhase = 0.f;
	float held = 0.f;
	float followed = 0.f;
	float lagged = 0.f;
	bool switchToB = false;

public:
	Outputs out;

	void setSampleRate(float sampleRate) {
		spring.setSampleRate(sampleRate);
	}

	void seed(std::uint32_t value) {
		noise.seed(value);
	}

	void step(const Controls& controls, const Inputs& inputs, float sampleTime) {
		for (std::size_t i = 0; i < oscillatorCount; ++i) {
			const auto& vco = controls.vco[i];
			// The first pitch jack is the keyboard bus. Jacks 2 and 3 override it independently.
			const float pitch = inputs.pitch[i].orNormal(inputs.pitch[0].orNormal())
				+ vco.tune / 12.f + inputs.fm[i].orNormal() * vco.fm;
			out.vco[i] = oscillators[i].step(pitch, vco.width, sampleTime);
		}

		out.noise = noise.step(controls.noiseColor, sampleTime);
		out.ring = limitVoltage(inputs.ringA.orNormal(out.vco[0][Sine]) * inputs.ringB.orNormal(out.vco[1][Sine]) / 5.f);
		clockPhase += .1f * std::exp2(controls.clockRate * 9.f) * sampleTime;
		if (clockPhase >= 1.f) {
			clockPhase -= 1.f;
		}
		out.clock = clockPhase < .5f ? 10.f : 0.f;
		if (sampleClock.step(inputs.clock.orNormal(out.clock))) {
			held = inputs.sample.orNormal(out.noise);
		}
		out.hold = held;
		if (switchClock.step(inputs.switchClock.orNormal(out.clock))) {
			switchToB = !switchToB;
		}
		out.switched = (switchToB ? inputs.switchB : inputs.switchA).orNormal();

		out.preamp = limitVoltage(inputs.preamp.orNormal() * std::exp2(controls.preampGain * 6.f));
		const float followHz = 2.f * std::exp2(controls.followerSpeed * 7.f);
		followed += smoothing(followHz, sampleTime) * (std::abs(out.preamp) - followed);
		out.follower = followed;
		out.cvMix = limitVoltage(controls.cvA * inputs.cvA.orNormal() + controls.cvB * inputs.cvB.orNormal());
		const float lagCoefficient = -std::expm1(-sampleTime / timeSeconds(controls.lag));
		lagged += lagCoefficient * (inputs.lag.orNormal(out.cvMix) - lagged);
		out.lag = lagged;

		const std::array<float, mixerChannelCount> mixerNormal{
			out.vco[0][Saw], out.vco[1][Pulse], out.vco[2][Triangle], out.noise, out.ring, out.preamp
		};
		float sum = 0.f;
		for (std::size_t i = 0; i < mixerChannelCount; ++i) {
			sum += controls.mixer[i] * inputs.mixer[i].orNormal(mixerNormal[i]);
		}
		out.mixer = limitVoltage(sum);

		const float cutoffPitch = controls.cutoff * 10.f + controls.filterCv * inputs.cutoff.orNormal();
		const float cutoff = 20.f * std::exp2(std::max(0.f, std::min(cutoffPitch, 10.f)));
		const float resonance = std::max(0.f, std::min(controls.resonance + inputs.resonance.orNormal() / 10.f, 1.f));
		out.filter = filter.step(inputs.filterAudio.orNormal(out.mixer), cutoff, resonance, controls.cascade, sampleTime);

		const float gateVoltage = inputs.gate.orNormal();
		const bool adsrStart = gate.step(gateVoltage);
		const bool arStart = arGate.step(inputs.arGate.orNormal(gateVoltage));
		const bool retrigger = trigger.step(inputs.retrigger.orNormal());
		out.ar = 10.f * ar.step(arGate.high, arStart || retrigger, timeSeconds(controls.arAttack),
			timeSeconds(0.f), 1.f, timeSeconds(controls.arRelease), sampleTime);
		out.adsr = 10.f * adsr.step(gate.high, adsrStart || retrigger, timeSeconds(controls.attack),
			timeSeconds(controls.decay), controls.sustain, timeSeconds(controls.release), sampleTime);

		const float gain = controls.bias + controls.envelopeAmount * inputs.vcaEnvelope.orNormal(out.adsr) / 10.f
			+ controls.vcaCv * inputs.vcaCv.orNormal() / 10.f;
		out.vca = limitVoltage(inputs.vcaAudio.orNormal(out.filter) * std::max(0.f, std::min(gain, 1.f)));

		const float dry = inputs.dry.orNormal(out.vca) + controls.filterMix * out.filter;
		const auto wet = spring.step(dry);
		out.wet = limitVoltage((wet[0] + wet[1]) * .5f);
		out.left = limitVoltage(controls.volume * (dry + controls.springMix * wet[0]));
		out.right = limitVoltage(controls.volume * (dry + controls.springMix * wet[1]));
	}
};

} // namespace perry
