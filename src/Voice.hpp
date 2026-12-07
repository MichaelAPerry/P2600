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
	bool wrapped = false;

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

	bool didWrap() const { return wrapped; }

	std::array<float, waveformCount> step(float pitch, float width, float sampleTime,
			bool reset = false, float referenceHz = middleC) {
		if (reset) {
			phase = 0.f;
		}
		const float frequency = referenceHz * std::exp2(std::max(-16.f, std::min(pitch, 16.f)));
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
		wrapped = phase >= 1.f;
		if (wrapped) {
			phase -= 1.f;
		}
		return {5.f * sine, 5.f * triangle, 5.f * saw, 5.f * pulse};
	}
};

class Noise {
	std::uint32_t state = 1;
	std::array<float, 3> low{};

public:
	void seed(std::uint32_t value) {
		state = value == 0 ? 1 : value;
	}

	float step(float color, float sampleTime, bool classic) {
		state ^= state << 13;
		state ^= state >> 17;
		state ^= state << 5;
		const float white = 10.f * (float(state >> 8) / 16777216.f) - 5.f;
		const float cutoff = 80.f * std::exp2(color * 8.f);
		low[0] += smoothing(classic ? 7.f : cutoff, sampleTime) * (white - low[0]);
		if (!classic) {
			return color * white + (1.f - color) * low[0];
		}
		low[1] += smoothing(180.f, sampleTime) * (white - low[1]);
		low[2] += smoothing(2600.f, sampleTime) * (white - low[2]);
		const float pink = .29f * white + .83f * low[2] + 1.57f * low[1] + 3.f * low[0];
		const float slow = 8.f * low[0];
		const float blend = 2.f * color;
		return limitVoltage(color < .5f ? (1.f - blend) * slow + blend * pink
			: (2.f - blend) * pink + (blend - 1.f) * white);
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
		float range = 0.f;
		float fm2 = 0.f;
		float fm3 = 0.f;
		float pwm = 0.f;
		bool low = false;
		bool sync = false;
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
	bool classic = false;
	float cutoffFine = 0.f;
	float filterKey = 0.f;
	float filterVco = 0.f;
	float arTime = 1.f, adsrTime = 1.f;
	bool manualGate = false;
	bool arClock = false;
	float ringA = 1.f, ringB = 1.f;
	bool ringAc = false;
	float noiseLevel = 1.f, sampleLevel = 1.f;
	float vcaAudio = 1.f, vcaRing = 0.f, vcaAr = 0.f;
	float outputVca = 1.f, pan = 0.f, reverbBalance = 0.f;
	int preampRange = 0;
	float followerLevel = 1.f;
	float cvBias = 0.f;
	bool glide = false, glideMomentary = false, duo = false, multiTrigger = false;
	int noteRepeat = 0;
	float glideTime = .4f, lfoRate = .48f, vibratoDelay = .32f, vibratoDepth = 0.f;

};

struct Inputs {
	std::array<Signal, oscillatorCount> pitch;
	std::array<Signal, oscillatorCount> fm;
	std::array<Signal, oscillatorCount> fm2;
	std::array<Signal, oscillatorCount> fm3;
	std::array<Signal, oscillatorCount> pwm;
	std::array<Signal, mixerChannelCount> mixer;
	Signal filterAudio, cutoff, resonance;
	Signal ringA, ringB, sample, clock;
	Signal gate, retrigger, arGate;
	Signal vcaAudio, vcaEnvelope, vcaCv;
	Signal dry, preamp, cvA, cvB, lag, switchA, switchB, switchClock;
	Signal filterKey, filterVco, vcaRing, vcaAr, outputVca, outputFilter, leftReturn, rightReturn;
	Signal follower, cvOne, cvThree, cvFive, cvSix, multiple, switchCommon;
	Signal keyPitch, upperPitch, keyGate, keyTrigger, vibrato;
};

struct Outputs {
	std::array<std::array<float, waveformCount>, oscillatorCount> vco{};
	float mixer = 0.f, filter = 0.f;
	float noise = 0.f, ring = 0.f, hold = 0.f, clock = 0.f;
	float ar = 0.f, adsr = 0.f, vca = 0.f;
	float wet = 0.f, left = 0.f, right = 0.f;
	float preamp = 0.f, follower = 0.f, cvMix = 0.f, lag = 0.f, switched = 0.f;
	float cvSecond = 0.f, switchA = 0.f, switchB = 0.f, multiple = 0.f, outputMix = 0.f;
	float keyPitch = 0.f, upperPitch = 0.f, keyGate = 0.f, keyTrigger = 0.f;
	float lfoSine = 0.f, lfoPulse = 0.f, lfoDelayed = 0.f;
};

class Voice {
	std::array<Oscillator, oscillatorCount> oscillators{{Oscillator{}, Oscillator{}, Oscillator{}}};
	Noise noise;
	Filter filter;
	Spring spring;
	Envelope ar, adsr;
	Gate gate, arGate, trigger, sampleClock, switchClock, keyboardGate, keyboardTrigger, repeatGate;
	float clockPhase = 0.f, lfoPhase = 0.f, keyAge = 0.f;
	float keyPitch = 0.f, keyboardPulse = 0.f;
	float held = 0.f, followed = 0.f, lagged = 0.f;
	float ringDcA = 0.f, ringDcB = 0.f;
	bool switchToB = false;

	void stepKeyboard(const Controls& c, const Inputs& in, float dt) {
		const float target = in.keyPitch.orNormal(in.pitch[0].orNormal());
		if (c.glide || c.glideMomentary) {
			keyPitch += -std::expm1(-dt / timeSeconds(c.glideTime)) * (target - keyPitch);
		} else {
			keyPitch = target;
		}
		out.keyPitch = keyPitch;
		out.upperPitch = in.upperPitch.orNormal(out.keyPitch);

		lfoPhase += .1f * std::exp2(8.f * c.lfoRate) * dt;
		if (lfoPhase >= 1.f) {
			lfoPhase -= 1.f;
		}
		out.lfoSine = 5.f * std::sin(2.f * pi * lfoPhase);
		out.lfoPulse = lfoPhase < .5f ? 5.f : -5.f;
		const bool noteOn = keyboardGate.step(in.keyGate.orNormal(in.gate.orNormal()));
		const bool externalTrigger = keyboardTrigger.step(in.keyTrigger.orNormal());
		if (noteOn || (c.multiTrigger && externalTrigger)) {
			keyAge = 0.f;
		}
		keyAge += dt;
		out.lfoDelayed = out.lfoSine * std::min(1.f, keyAge / timeSeconds(c.vibratoDelay));
		const bool repeatEdge = repeatGate.step(out.lfoPulse);
		const bool repeats = c.noteRepeat == 2 || (c.noteRepeat == 1 && keyboardGate.high);
		if (noteOn || (c.multiTrigger && externalTrigger) || (repeats && repeatEdge)) {
			keyboardPulse = .002f;
		}
		out.keyGate = (repeats ? repeatGate.high : keyboardGate.high) ? 10.f : 0.f;
		out.keyTrigger = keyboardPulse > 0.f ? 10.f : 0.f;
		keyboardPulse = std::max(0.f, keyboardPulse - dt);
	}

	void stepEnvelopes(const Controls& c, const Inputs& in, float dt) {
		const float manual = c.manualGate ? 10.f : 0.f;
		const float gateVoltage = std::max(manual, in.gate.orNormal(c.classic ? out.keyGate : 0.f));
		const float arNormal = c.arClock ? in.clock.orNormal(out.clock) : gateVoltage;
		const bool adsrStart = gate.step(gateVoltage);
		const bool arStart = arGate.step(std::max(manual, in.arGate.orNormal(arNormal)));
		const bool retrigger = trigger.step(in.retrigger.orNormal(c.classic ? out.keyTrigger : 0.f));
		out.ar = 10.f * ar.step(arGate.high, arStart || retrigger, timeSeconds(c.arAttack) * c.arTime,
			timeSeconds(0.f), 1.f, timeSeconds(c.arRelease) * c.arTime, dt);
		out.adsr = 10.f * adsr.step(gate.high, adsrStart || retrigger, timeSeconds(c.attack) * c.adsrTime,
			timeSeconds(c.decay) * c.adsrTime, c.sustain, timeSeconds(c.release) * c.adsrTime, dt);
	}

	void stepOscillators(const Controls& c, const Inputs& in, float dt) {
		const std::array<float, oscillatorCount> fmOne{out.hold, out.hold, out.noise};
		const std::array<float, oscillatorCount> fmThree{out.lfoSine, out.vco[0][Pulse], out.vco[1][Sine]};
		const std::array<float, oscillatorCount> pulseMod{0.f, out.noise, out.adsr};
		const float vibrato = in.vibrato.orNormal(out.lfoDelayed) * c.vibratoDepth * .075f;
		for (std::size_t i = 0; i < oscillatorCount; ++i) {
			const auto& vco = c.vco[i];
			const float keyboard = c.classic ? (i > 0 && c.duo ? out.upperPitch : out.keyPitch)
				: in.pitch[0].orNormal();
			// The LF range disconnects the keyboard bus but still accepts a patched pitch signal.
			const float note = in.pitch[i].orNormal(vco.low ? 0.f : keyboard);
			const float modulation = vco.fm * in.fm[i].orNormal(c.classic ? fmOne[i] : 0.f)
				+ vco.fm2 * in.fm2[i].orNormal(out.adsr)
				+ vco.fm3 * in.fm3[i].orNormal(fmThree[i]);
			const float pitch = note + vco.tune / 12.f + vco.range + modulation + (vco.low ? 0.f : vibrato);
			const float width = vco.width + vco.pwm * in.pwm[i].orNormal(pulseMod[i]) / 10.f;
			const bool reset = i > 0 && vco.sync && oscillators[0].didWrap();
			out.vco[i] = oscillators[i].step(pitch, width, dt, reset, vco.low ? 1.f : middleC);
		}
	}

	void stepUtilities(const Controls& c, const Inputs& in, float dt) {
		out.noise = c.noiseLevel * noise.step(c.noiseColor, dt, c.classic);
		const float ringA = c.ringA * in.ringA.orNormal(out.vco[0][c.classic ? Saw : Sine]);
		const float ringB = c.ringB * in.ringB.orNormal(out.vco[1][Sine]);
		const float dcCoefficient = smoothing(18.f, dt);
		ringDcA += dcCoefficient * (ringA - ringDcA);
		ringDcB += dcCoefficient * (ringB - ringDcB);
		out.ring = limitVoltage((ringA - (c.ringAc ? ringDcA : 0.f)) * (ringB - (c.ringAc ? ringDcB : 0.f)) / 5.f);

		if (sampleClock.step(in.clock.orNormal(out.clock))) {
			held = limitVoltage(c.sampleLevel * in.sample.orNormal(out.noise));
		}
		out.hold = held;
		if (switchClock.step(in.switchClock.orNormal(out.clock))) {
			switchToB = !switchToB;
		}
		out.switched = (switchToB ? in.switchB : in.switchA).orNormal();
		out.switchA = switchToB ? 0.f : in.switchCommon.orNormal();
		out.switchB = switchToB ? in.switchCommon.orNormal() : 0.f;
		out.multiple = in.multiple.orNormal();

		const float preampGain = c.classic
			? std::pow(10.f, c.preampGain * (c.preampRange + 1))
			: std::exp2(c.preampGain * 6.f);
		out.preamp = limitVoltage(in.preamp.orNormal() * preampGain);
		const float followHz = 2.f * std::exp2(c.followerSpeed * 7.f);
		followed += smoothing(followHz, dt) * (std::abs(in.follower.orNormal(out.preamp)) - followed);
		out.follower = std::min(10.f, followed * c.followerLevel);

		const float mixed = c.cvA * in.cvA.orNormal(c.classic ? -10.f : 0.f)
			+ c.cvB * in.cvB.orNormal(c.classic ? out.keyPitch : 0.f);
		out.cvMix = c.classic ? limitVoltage(-(in.cvOne.orNormal() + mixed + in.cvThree.orNormal())) : limitVoltage(mixed);
		out.cvSecond = limitVoltage(-(in.cvFive.orNormal() + c.cvBias * in.cvSix.orNormal(10.f)));
		const float lagCoefficient = -std::expm1(-dt / timeSeconds(c.lag));
		lagged += lagCoefficient * (in.lag.orNormal(c.classic ? out.follower : out.cvMix) - lagged);
		out.lag = lagged;
	}

	void stepSignalPath(const Controls& c, const Inputs& in, float dt) {
		const std::array<float, mixerChannelCount> mixerNormal{
			out.vco[0][c.classic ? Pulse : Saw], out.vco[1][Pulse], out.vco[2][c.classic ? Saw : Triangle],
			out.noise, out.ring, out.preamp
		};
		float sum = 0.f;
		for (std::size_t i = 0; i < mixerChannelCount; ++i) {
			sum += c.mixer[i] * in.mixer[i].orNormal(mixerNormal[i]);
		}
		out.mixer = limitVoltage(sum);
		const float cutoffPitch = c.cutoff * 10.f + c.cutoffFine
			+ c.filterCv * in.cutoff.orNormal(c.classic ? out.adsr : 0.f)
			+ c.filterKey * in.filterKey.orNormal(out.keyPitch)
			+ c.filterVco * in.filterVco.orNormal(out.vco[1][Sine]);
		const float cutoff = 20.f * std::exp2(std::max(c.classic ? -1.f : 0.f, std::min(cutoffPitch, 10.f)));
		const float resonance = std::max(0.f, std::min(c.resonance + in.resonance.orNormal() / 10.f, 1.f));
		out.filter = filter.step(in.filterAudio.orNormal(out.mixer), cutoff, resonance, c.cascade, dt);

		const float envelope = in.vcaEnvelope.orNormal(out.adsr) / 10.f;
		const float curve = c.classic ? envelope * std::abs(envelope) : envelope;
		const float gain = c.bias + c.envelopeAmount * curve + c.vcaAr * in.vcaAr.orNormal(out.ar) / 10.f
			+ c.vcaCv * in.vcaCv.orNormal() / 10.f;
		const float audio = c.vcaAudio * in.vcaAudio.orNormal(out.filter) + c.vcaRing * in.vcaRing.orNormal(out.ring);
		out.vca = limitVoltage(audio * std::max(0.f, std::min(gain, 1.f)));

		const float dry = c.outputVca * in.outputVca.orNormal(in.dry.orNormal(out.vca))
			+ c.filterMix * in.outputFilter.orNormal(out.filter);
		out.outputMix = limitVoltage(dry);
		const auto wet = spring.step(dry);
		out.wet = limitVoltage((wet[0] + wet[1]) * .5f);
		const float left = in.leftReturn.orNormal(dry * std::min(1.f, 1.f - c.pan));
		const float right = in.rightReturn.orNormal(dry * std::min(1.f, 1.f + c.pan));
		out.left = limitVoltage(c.volume * (left + c.springMix * std::min(1.f, 1.f - c.reverbBalance) * wet[0]));
		out.right = limitVoltage(c.volume * (right + c.springMix * std::min(1.f, 1.f + c.reverbBalance) * wet[1]));
	}

public:
	Outputs out;

	void setSampleRate(float sampleRate) {
		spring.setSampleRate(sampleRate);
	}

	void seed(std::uint32_t value) {
		noise.seed(value);
	}

	void step(const Controls& controls, const Inputs& inputs, float sampleTime) {
		clockPhase += .1f * std::exp2(controls.clockRate * 9.f) * sampleTime;
		if (clockPhase >= 1.f) {
			clockPhase -= 1.f;
		}
		out.clock = clockPhase < .5f ? 10.f : 0.f;
		stepKeyboard(controls, inputs, sampleTime);
		stepEnvelopes(controls, inputs, sampleTime);
		stepOscillators(controls, inputs, sampleTime);
		stepUtilities(controls, inputs, sampleTime);
		stepSignalPath(controls, inputs, sampleTime);
	}
};

} // namespace perry
