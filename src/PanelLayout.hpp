// Included after the module definition so the front panel shares its parameter and port IDs.
struct Perry2600Widget : ModuleWidget {
	using IDs = Perry2600;

	widget::FramebufferWidget* background;
	perry::PanelArtwork* artwork;

	explicit Perry2600Widget(Perry2600* synth) {
		setModule(synth);
		background = new widget::FramebufferWidget;
		background->box.size = Vec(110 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT);
		artwork = new perry::PanelArtwork;
		artwork->box.size = background->box.size;
		background->addChild(artwork);
		setPanel(background);

		for (float x : {3.7f, 555.1f}) {
			for (float y : {4.f, 124.5f}) {
				addChild(createWidgetCentered<ScrewSilver>(mm2px(Vec(x, y))));
			}
		}

		oscillators();
		filter();
		envelopes();
		amplifier();
		outputMixer();
		keyboard();
		preamp();
		ringAndNoise();
		processor();
		multiple();
		sampleAndSwitch();
	}

	void step() override {
		auto* synth = getModule<Perry2600>();
		if (synth && artwork->skin != synth->skin) {
			artwork->skin = synth->skin;
			background->dirty = true;
		}
		ModuleWidget::step();
	}

	void appendContextMenu(ui::Menu* menu) override {
		auto* synth = getModule<Perry2600>();
		if (!synth) {
			return;
		}
		menu->addChild(new ui::MenuSeparator);
		menu->addChild(createSubmenuItem("Panel finish", "", [synth](ui::Menu* submenu) {
			const std::array<const char*, 3> names{"Black", "Grey", "Blue"};
			for (std::size_t i = 0; i < names.size(); ++i) {
				const auto skin = static_cast<perry::PanelSkin>(i);
				submenu->addChild(createCheckMenuItem(names[i], "", [synth, skin]() {
					return synth->skin == skin;
				}, [synth, skin]() {
					synth->skin = skin;
				}));
			}
		}));
		menu->addChild(createCheckMenuItem("Use classic 2600 routings", "", [synth]() {
			return synth->classicRouting.load(std::memory_order_relaxed);
		}, [synth]() {
			const bool enabled = synth->classicRouting.load(std::memory_order_relaxed);
			synth->classicRouting.store(!enabled, std::memory_order_relaxed);
		}));
	}

	void section(float x, float y, float width, float height, const char* name) {
		artwork->sections.push_back({x, y, width, height, name});
	}

	void label(float x, float y, std::string title, bool accent = false, float size = 2.08f) {
		artwork->labels.push_back({x, y, size, std::move(title), NVG_ALIGN_CENTER, accent});
	}

	void slide(float x1, float y1, float x2, float y2, int id, const char* name, float preview = .5f) {
		auto* fader = createParam<perry::Fader>(mm2px(Vec(x1, y1)), module, id);
		fader->box.size = mm2px(Vec(x2 - x1, y2 - y1));
		fader->horizontal = (x2 - x1) > (y2 - y1);
		fader->preview = preview;
		if (auto* synth = getModule<Perry2600>()) {
			fader->skin = &synth->skin;
		}
		addParam(fader);
		label((x1 + x2) / 2.f, y1 - 1.25f, name);
	}

	void h(float x1, float x2, float y, int id, const char* name, float preview = .5f) {
		slide(x1, y - 2.7f, x2, y + 3.3f, id, name, preview);
	}

	void v(float x, float y1, float y2, int id, const char* name, float preview = .5f) {
		slide(x - 3.9f, y1, x + 3.9f, y2, id, name, preview);
	}

	template <typename T = CKSS>
	void toggle(float x, float y, int id, const char* name) {
		addParam(createParamCentered<T>(mm2px(Vec(x, y)), module, id));
		label(x, y - 4.9f, name);
	}

	void in(float x, float y, int id, const char* name) {
		addInput(createInputCentered<DarkPJ301MPort>(mm2px(Vec(x, y)), module, id));
		label(x, y + 5.5f, name);
	}

	void out(float x, float y, int id, const char* name) {
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(x, y)), module, id));
		label(x, y + 5.5f, name, true);
	}

	void oscillators() {
		const std::array<const char*, 3> names{"OSCILLATOR 1", "OSCILLATOR 2", "OSCILLATOR 3"};
		const std::array<const char*, 3> firstFm{"HOLD", "HOLD", "NOISE"};
		const std::array<const char*, 3> thirdFm{"LFO", "OSC 1", "OSC 2"};
		for (std::size_t i = 0; i < names.size(); ++i) {
			const float x = 8.f + 68.f * i;
			const int p = IDs::VCO_PARAM + 3 * i;
			const int extra = IDs::VCO_EXT_PARAM + 5 * i;
			const int port = IDs::VCO_EXT_IN + 3 * i;
			const int wave = IDs::VCO_OUT + perry::waveformCount * i;
			section(x, 13.f, 66.f, 72.f, names[i]);

			h(x + 5.f, x + 53.f, 26.f, extra, "INITIAL FREQUENCY", i == 0 ? .41f : .49f);
			h(x + 5.f, x + 53.f, 34.f, p, "TUNING");
			h(x + 5.f, x + 53.f, 42.f, p + 2, "PULSE WIDTH", i == 0 ? .4f : .52f);
			if (i > 0) {
				toggle(x + 59.f, 36.f, i == 1 ? IDs::SYNC_2 : IDs::SYNC_3, "SYNC");
			}

			out(x + 8.f, 50.f, wave + perry::Sine, "SINE");
			out(x + 24.f, 50.f, wave + perry::Triangle, "TRI");
			out(x + 40.f, 50.f, wave + perry::Saw, "SAW");
			out(x + 56.f, 50.f, wave + perry::Pulse, "PULSE");

			toggle(x + 8.f, 68.f, extra + 1, "AUD/LF");
			v(x + 20.f, 60.f, 72.5f, p + 1, "FM 1", .45f);
			v(x + 32.f, 60.f, 72.5f, extra + 2, "FM 2", .55f);
			v(x + 44.f, 60.f, 72.5f, extra + 3, "FM 3", .39f);
			v(x + 56.f, 60.f, 72.5f, extra + 4, "PWM", .62f);
			in(x + 8.f, 77.f, IDs::VCO_IN + 2 * i, "V/OCT");
			in(x + 20.f, 77.f, IDs::VCO_IN + 2 * i + 1, firstFm[i]);
			in(x + 32.f, 77.f, port, "ADSR");
			in(x + 44.f, 77.f, port + 1, thirdFm[i]);
			in(x + 56.f, 77.f, port + 2, i == 1 ? "NOISE" : i == 2 ? "ADSR" : "PWM");
		}
	}

	void filter() {
		section(212.f, 13.f, 109.f, 72.f, "VOLTAGE-CONTROLLED FILTER");
		h(219.f, 270.f, 26.f, IDs::CUTOFF, "INITIAL FREQUENCY", .73f);
		h(219.f, 270.f, 34.f, IDs::CUTOFF_FINE, "FINE");
		h(219.f, 270.f, 42.f, IDs::RESONANCE, "RESONANCE", .22f);
		toggle(279.f, 39.f, IDs::FILTER_MODE, "VCF");
		label(287.f, 36.1f, "4072", true, 1.95f);
		label(287.f, 41.9f, "4012", true, 1.95f);
		in(297.f, 27.f, IDs::FILTER_IN, "AUDIO IN");
		out(312.f, 27.f, IDs::FILTER_OUT, "VCF OUT");
		in(297.f, 43.f, IDs::RESONANCE_IN, "RES CV");
		out(312.f, 43.f, IDs::MIX_OUT, "VCF MIX");

		const std::array<int, 6> order{4, 0, 1, 2, 3, 5};
		const std::array<const char*, 6> sources{"RING", "OSC 1", "OSC 2", "OSC 3", "NOISE", "PRE"};
		for (std::size_t i = 0; i < order.size(); ++i) {
			const float x = 219.f + i * 10.75f;
			v(x, 56.f, 72.5f, IDs::MIX_LEVEL + order[i], "AUDIO", i == 1 ? .65f : .12f);
			in(x, 77.f, IDs::MIX_IN + order[i], sources[i]);
		}
		v(284.f, 56.f, 72.5f, IDs::KEY_TRACK, "CV");
		v(296.f, 56.f, 72.5f, IDs::FILTER_CV, "CV");
		v(308.f, 56.f, 72.5f, IDs::FILTER_VCO, "CV");
		in(284.f, 77.f, IDs::FILTER_KEY_IN, "KEY CV");
		in(296.f, 77.f, IDs::CUTOFF_IN, "ADSR");
		in(308.f, 77.f, IDs::FILTER_VCO_IN, "OSC 2");
	}

	void envelopes() {
		section(323.f, 13.f, 70.f, 72.f, "ENVELOPES");
		label(350.f, 22.f, "ADSR", true);
		v(330.f, 29.f, 47.f, IDs::ATTACK, "ATTACK", .23f);
		v(342.f, 29.f, 47.f, IDs::DECAY, "DECAY", .47f);
		v(354.f, 29.f, 47.f, IDs::SUSTAIN, "SUSTAIN", .65f);
		v(366.f, 29.f, 47.f, IDs::RELEASE, "RELEASE", .42f);
		out(385.f, 29.f, IDs::ADSR_OUT, "ADSR");
		toggle<CKSSThree>(385.f, 45.f, IDs::ADSR_TIME, "TIME ×");

		label(350.f, 53.f, "AR", true);
		v(330.f, 60.f, 72.5f, IDs::AR_ATTACK, "ATTACK", .23f);
		v(342.f, 60.f, 72.5f, IDs::AR_RELEASE, "RELEASE", .42f);
		toggle<TL1105>(355.f, 66.f, IDs::MANUAL_GATE, "MANUAL");
		toggle<CKSSThree>(370.f, 66.f, IDs::AR_TIME, "TIME ×");
		toggle(385.f, 66.f, IDs::AR_CLOCK, "KEY/CLK");
		in(330.f, 77.f, IDs::GATE_IN, "GATE");
		in(342.f, 77.f, IDs::RETRIGGER_IN, "TRIG");
		in(355.f, 77.f, IDs::AR_GATE_IN, "AR GATE");
		out(385.f, 77.f, IDs::AR_OUT, "AR OUT");
	}

	void amplifier() {
		section(395.f, 13.f, 56.f, 72.f, "VOLTAGE-CONTROLLED AMP");
		v(405.f, 25.f, 47.f, IDs::VCA_BIAS, "BIAS", .14f);
		out(431.f, 27.f, IDs::VCA_OUT, "VCA OUT");
		h(415.f, 436.f, 45.f, IDs::VCA_CV, "EXTRA CV AMT");
		in(445.f, 45.f, IDs::VCA_CV_IN, "CV");

		v(402.f, 56.f, 72.5f, IDs::VCA_AUDIO, "AUDIO", .93f);
		v(415.f, 56.f, 72.5f, IDs::VCA_RING, "AUDIO", .16f);
		v(428.f, 56.f, 72.5f, IDs::VCA_AR, "LINEAR");
		v(441.f, 56.f, 72.5f, IDs::VCA_ENVELOPE, "EXP", .77f);
		in(402.f, 77.f, IDs::VCA_IN, "VCF");
		in(415.f, 77.f, IDs::VCA_RING_IN, "RING");
		in(428.f, 77.f, IDs::VCA_AR_IN, "AR");
		in(441.f, 77.f, IDs::ENVELOPE_IN, "ADSR");
	}

	void outputMixer() {
		section(453.f, 13.f, 97.f, 72.f, "OUTPUT MIXER & REVERB");
		out(469.f, 26.f, IDs::LEFT_OUT, "LEFT");
		out(489.f, 26.f, IDs::RIGHT_OUT, "RIGHT");
		out(531.f, 26.f, IDs::PHONES_OUT, "STEREO");
		addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(542.f, 26.f)), module, IDs::SIGNAL_LIGHT));
		in(469.f, 44.f, IDs::LEFT_RETURN_IN, "L DIRECT");
		in(489.f, 44.f, IDs::RIGHT_RETURN_IN, "R DIRECT");
		h(508.f, 544.f, 43.f, IDs::PAN, "PAN");

		v(463.f, 56.f, 72.5f, IDs::FILTER_MIX, "VCF LEVEL", .13f);
		v(480.f, 56.f, 72.5f, IDs::OUTPUT_VCA, "VCA LEVEL", .84f);
		v(497.f, 56.f, 72.5f, IDs::SPRING_MIX, "SPRING", .23f);
		v(514.f, 56.f, 72.5f, IDs::REVERB_BALANCE, "WET BAL");
		v(531.f, 56.f, 72.5f, IDs::VOLUME, "LEVEL", .75f);
		in(463.f, 77.f, IDs::OUTPUT_FILTER_IN, "VCF");
		in(480.f, 77.f, IDs::OUTPUT_VCA_IN, "VCA");
		out(497.f, 77.f, IDs::WET_OUT, "REVERB");
		out(514.f, 77.f, IDs::OUTPUT_MIX_OUT, "MIX OUT");
		in(531.f, 77.f, IDs::DRY_IN, "DRY IN");
	}

	void keyboard() {
		section(8.f, 86.5f, 116.f, 37.5f, "KEYBOARD, PORTAMENTO & VIBRATO");
		in(15.f, 95.5f, IDs::KEY_PITCH_IN, "PITCH");
		in(24.f, 95.5f, IDs::UPPER_PITCH_IN, "UPPER");
		in(33.f, 95.5f, IDs::KEY_GATE_IN, "GATE");
		in(42.f, 95.5f, IDs::KEY_TRIGGER_IN, "TRIG");
		in(51.f, 95.5f, IDs::VIBRATO_IN, "VIB");
		out(60.f, 95.5f, IDs::KEY_PITCH_OUT, "CV");
		out(69.f, 95.5f, IDs::UPPER_PITCH_OUT, "UPPER");
		out(78.f, 95.5f, IDs::KEY_GATE_OUT, "GATE");
		out(87.f, 95.5f, IDs::KEY_TRIGGER_OUT, "TRIG");
		out(96.f, 95.5f, IDs::LFO_SINE_OUT, "SINE");
		out(105.f, 95.5f, IDs::LFO_PULSE_OUT, "PULSE");
		out(114.f, 95.5f, IDs::LFO_DELAYED_OUT, "DELAY");

		toggle(16.f, 113.f, IDs::GLIDE, "GLIDE");
		toggle<TL1105>(26.f, 113.f, IDs::GLIDE_MOMENTARY, "MOM");
		v(38.f, 109.f, 122.f, IDs::GLIDE_TIME, "TIME", .41f);
		v(50.f, 109.f, 122.f, IDs::LFO_RATE, "SPEED", .48f);
		v(63.f, 109.f, 122.f, IDs::VIBRATO_DELAY, "DELAY", .32f);
		v(76.f, 109.f, 122.f, IDs::VIBRATO_DEPTH, "DEPTH", .14f);
		toggle<CKSSThree>(89.f, 113.f, IDs::NOTE_REPEAT, "REPEAT");
		toggle(103.f, 113.f, IDs::DUO, "MONO/DUO");
		toggle(116.f, 113.f, IDs::MULTI_TRIGGER, "RETRIG");
	}

	void preamp() {
		section(126.f, 86.5f, 58.f, 37.5f, "PREAMP / ENV FOLLOWER");
		v(134.f, 97.f, 112.f, IDs::PREAMP_GAIN, "GAIN", .18f);
		v(147.f, 97.f, 112.f, IDs::FOLLOWER_SPEED, "SPEED", .48f);
		v(160.f, 97.f, 112.f, IDs::FOLLOWER_LEVEL, "LEVEL");
		toggle<CKSSThree>(175.f, 103.f, IDs::PREAMP_RANGE, "RANGE");
		in(133.f, 116.f, IDs::PREAMP_IN, "AUDIO");
		out(146.f, 116.f, IDs::PREAMP_OUT, "PRE");
		in(161.f, 116.f, IDs::FOLLOWER_IN, "ENV IN");
		out(175.f, 116.f, IDs::FOLLOWER_OUT, "ENV");
	}

	void ringAndNoise() {
		section(186.f, 86.5f, 47.f, 37.5f, "RING MODULATOR");
		v(194.f, 97.f, 112.f, IDs::RING_A_LEVEL, "A LEVEL", .83f);
		v(207.f, 97.f, 112.f, IDs::RING_B_LEVEL, "B LEVEL", .88f);
		toggle(224.f, 103.f, IDs::RING_AC, "DC/AC");
		in(194.f, 116.f, IDs::RING_A_IN, "OSC 1");
		in(207.f, 116.f, IDs::RING_B_IN, "OSC 2");
		out(224.f, 116.f, IDs::RING_OUT, "RING");

		section(235.f, 86.5f, 41.f, 37.5f, "NOISE");
		v(244.f, 98.f, 116.f, IDs::NOISE_COLOR, "COLOR", .89f);
		v(257.f, 98.f, 116.f, IDs::NOISE_LEVEL, "LEVEL", .84f);
		out(269.f, 116.f, IDs::NOISE_OUT, "OUT");
	}

	void processor() {
		section(278.f, 86.5f, 119.f, 37.5f, "VOLTAGE PROCESSOR");
		h(283.f, 307.f, 103.f, IDs::CV_A, "INPUT 2");
		h(312.f, 336.f, 103.f, IDs::CV_B, "INPUT 4");
		h(341.f, 365.f, 103.f, IDs::CV_BIAS, "INPUT 6");
		h(370.f, 392.f, 103.f, IDs::LAG, "LAG TIME", .28f);

		in(285.f, 116.f, IDs::CV_ONE_IN, "1");
		in(296.f, 116.f, IDs::CV_A_IN, "2 / −10");
		in(307.f, 116.f, IDs::CV_THREE_IN, "3");
		in(318.f, 116.f, IDs::CV_B_IN, "4 / KEY");
		out(329.f, 116.f, IDs::CV_MIX_OUT, "INV 1");
		in(341.f, 116.f, IDs::CV_FIVE_IN, "5");
		in(352.f, 116.f, IDs::CV_SIX_IN, "6 / +10");
		out(363.f, 116.f, IDs::CV_SECOND_OUT, "INV 2");
		in(375.f, 116.f, IDs::LAG_IN, "ENV");
		out(389.f, 116.f, IDs::LAG_OUT, "LAG");
	}

	void multiple() {
		section(399.f, 86.5f, 45.f, 37.5f, "MULTIPLE");
		in(405.f, 108.f, IDs::MULTIPLE_IN, "IN");
		out(416.f, 108.f, IDs::MULT_1_OUT, "1");
		out(427.f, 108.f, IDs::MULT_2_OUT, "2");
		out(438.f, 108.f, IDs::MULT_3_OUT, "3");
	}

	void sampleAndSwitch() {
		section(446.f, 86.5f, 50.f, 37.5f, "SAMPLE & HOLD");
		v(458.f, 97.f, 112.f, IDs::SAMPLE_LEVEL, "LEVEL", .85f);
		v(477.f, 97.f, 112.f, IDs::CLOCK_RATE, "RATE", .35f);
		in(452.f, 116.f, IDs::SAMPLE_IN, "NOISE");
		in(464.f, 116.f, IDs::CLOCK_IN, "EXT CLK");
		out(477.f, 116.f, IDs::HOLD_OUT, "HOLD");
		out(489.f, 116.f, IDs::CLOCK_OUT, "CLOCK");

		section(498.f, 86.5f, 52.f, 37.5f, "ELECTRONIC SWITCH");
		in(505.f, 98.f, IDs::SWITCH_A_IN, "A IN");
		in(517.f, 98.f, IDs::SWITCH_B_IN, "B IN");
		in(529.f, 98.f, IDs::SWITCH_COMMON_IN, "C IN");
		in(541.f, 98.f, IDs::SWITCH_CLOCK_IN, "CLOCK");
		out(505.f, 116.f, IDs::SWITCH_A_OUT, "A OUT");
		out(517.f, 116.f, IDs::SWITCH_B_OUT, "B OUT");
		out(529.f, 116.f, IDs::SWITCH_OUT, "C OUT");
	}
};
