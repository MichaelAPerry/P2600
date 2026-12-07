# Perry 2600

Perry 2600 is an independent semi-modular synthesizer for VCV Rack 2. A single 110 HP panel places three oscillators, the filter, envelopes, amplifier, and output mixer across the upper row. The keyboard and utilities sit below. Frequency and tuning use horizontal faders. Levels and modulation use vertical faders.

![Perry 2600 with faders in VCV Rack 2](docs/Perry2600.png)

## Install and play

1. Download the `.vcvplugin` for your platform from [GitHub Releases](https://github.com/MichaelAPerry/P2600/releases).
2. In Rack, choose **Help → Open user folder**. Put the downloaded file in the platform-specific `plugins-*` folder and restart Rack. Search for **Perry 2600** in the module browser.
3. Patch pitch and gate from MIDI-CV or a sequencer to **PITCH** and **GATE** in the lower-left keyboard section. Patch **LEFT** and **RIGHT** to your Rack audio interface. Raise **BIAS** in the amplifier for a drone.
4. Right-click the panel and choose **Panel finish → Black, Grey, or Blue**. Rack saves the choice with each instance. The **VCF** switch separately selects the 4012-style ladder or 4072-style cascade.

[See the Black, Grey, and Blue finishes side by side](docs/PanelFinishes.png).

See the [Rack installation guide](https://vcvrack.com/manual/Installing#Installing-plugins-not-available-on-the-VCV-Library) for plugin folder details.

## Normalled routing

Patching an input replaces its normal signal even when the cable is at 0 V. Taking an output leaves the internal signal connected. Panel labels beneath normalled jacks identify their sources.

| Section | Signal flow |
| --- | --- |
| Keyboard and vibrato | **PITCH** follows the portamento fader while **GLIDE** or **MOM** is on. In **DUO** mode, the **UPPER** input feeds oscillators 2 and 3. The LFO supplies sine, pulse, and delayed sine outputs. **VIB** overrides the delayed sine for oscillator vibrato. Use **REPEAT** for gate-held or automatic repeats and **RETRIG** to use the dedicated keyboard trigger input. |
| Oscillators | Oscillator 1 receives keyboard pitch. Oscillators 2 and 3 follow it in mono mode. Each **V/OCT** input can override its pitch. The **AUD/LF** switch disconnects the normal keyboard pitch in LF mode. Oscillators 2 and 3 can hard-sync to oscillator 1. The columns normal hold, noise, ADSR, LFO, and oscillator signals into the FM and PWM jacks. |
| Filter | Audio faders receive ring modulation, oscillator 1 pulse, oscillator 2 pulse, oscillator 3 saw, and noise. The sixth fader adds the preamp. **AUDIO IN** replaces the whole filter mixer. The filter CV faders receive keyboard CV, ADSR, and oscillator 2 sine. |
| Envelopes | The gate bus normally fires AR and ADSR. The ADSR gate and AR gate each have an override. The AR **KEY/CLK** switch selects the gate bus or sample-and-hold clock. **TRIG** retriggers either envelope while its gate is high. **MANUAL** fires both, and the two time switches select ×0.5, ×1, or ×2. |
| Amplifier and output | Filter and ring audio feed the VCA. AR feeds the linear control and ADSR feeds the exponential control. The output mixer combines filter and VCA audio, then sends it to pan and spring-style reverb. Left and right direct inputs are available. The **STEREO** jack carries left and right on Rack channels 1 and 2. |
| Preamp, ring and noise | The preamp has ×10, ×100 and ×1000 ranges. It feeds the envelope follower unless **ENV IN** is patched. Ring modulation uses oscillator 1 saw and oscillator 2 sine with switchable DC or AC coupling. The noise color fader moves from slow noise through pink-style noise to white noise. |
| Voltage processor and multiple | Inverter 1 sums inputs 1–4. Input 2 normals to −10 V and input 4 to keyboard CV. Inverter 2 sums inputs 5 and 6, with +10 V normalled to input 6. Lag follows the envelope follower unless patched. The multiple copies every channel of its input to three outputs. |
| Sample and hold and switch | The sample input normally receives noise and the clock input normally receives the internal clock. Each rising edge at the electronic switch alternates between A and B. Use **A IN** and **B IN** to select one signal at **C OUT**, or **C IN** to send a signal to the active A or B output. |

The voice processes the first channel of polyphonic signal inputs. To play a duophonic patch, supply a second pitch CV to **UPPER**. Envelope and clock outputs use 0–10 V. Oscillators nominally output ±5 V.

Patches saved with Perry 2600 v2.0.0 retain their former normalled sources when loaded. To use the revised routing in one of those instances, right-click and enable **Use classic 2600 routings**.

## Build

Extract the official [VCV Rack 2 SDK](https://vcvrack.com/downloads/) and install its platform build tools. Perry 2600 was built against SDK 2.6.6.

```sh
make -j RACK_DIR=/absolute/path/to/Rack-SDK
make test RACK_DIR=/absolute/path/to/Rack-SDK
make dist RACK_DIR=/absolute/path/to/Rack-SDK
```

The package appears in `dist/`. The filter and reverb are digital voicings inspired by the hardware. Source is available under the [MIT license](LICENSE).
