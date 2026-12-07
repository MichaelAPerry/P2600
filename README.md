# Perry 2600

Perry 2600 is a native semi-modular synthesizer for VCV Rack 2. It fits the voice and patch points of a 2600-inspired instrument into one 90 HP module. The panel and DSP are original, with two digital filter voicings and a stereo spring-style reverb.

![Perry 2600 panel in VCV Rack 2](docs/Perry2600.png)

## Install

1. Download the `.vcvplugin` for your platform from [GitHub Releases](https://github.com/MichaelAPerry/P2600/releases).
2. In VCV Rack 2, choose **Help → Open user folder**. Put the downloaded file in the platform-specific `plugins-*` folder, such as `plugins-lin-x64`, and restart Rack.
3. Open the module browser and search for **Perry 2600**.

See VCV's [Installing Rack](https://vcvrack.com/manual/Installing#Installing-plugins-not-available-on-the-VCV-Library) guide for the plugin folder on each platform. You can also build from source with the Rack SDK.

## Play a note

- Patch **V/OCT** and **GATE** from a MIDI-CV module or sequencer to oscillator 1 **V/OCT** and the envelope section’s **GATE**.
- Patch **LEFT** and **RIGHT** to a Rack audio output module. The factory settings use oscillator 1’s saw wave and the ADSR envelope. Raise **BIAS** for a drone.
- Raise the mixer’s **OSC 2** and **OSC 3** levels to add their pulse and triangle waves. Their pitch follows oscillator 1 unless you patch their individual **V/OCT** inputs.
- Try **HOLD → CUTOFF CV** and raise the filter’s **CV AMT**. The internal clock samples noise whenever the sample-and-hold inputs are empty.

## Internal routing

Patching an input replaces its internal source even when the incoming signal is at 0 V. Patched outputs leave the internal routes connected. The voice is monophonic and reads the first channel of polyphonic inputs.

| Destination | Internal source |
| --- | --- |
| Mixer inputs 1–6 | Oscillator 1 saw, oscillator 2 pulse, oscillator 3 triangle, noise, ring modulator, preamp |
| Filter audio | Mixer |
| Ring modulator A and B | Oscillators 1 and 2 sine |
| Sample and hold | Noise sampled on the internal clock. Patched signal and clock inputs can be used independently. |
| Electronic switch clock | Internal clock. Each rising edge alternates between inputs A and B. |
| Envelope gates | Shared keyboard gate. The AR gate can be patched separately. `TRIG` retriggers each envelope whose gate is high. |
| VCA audio and envelope | Filter audio and ADSR. `BIAS` adds initial gain, and the VCA's additional CV input has its own bipolar amount. |
| Output and spring send | VCA audio plus the optional direct filter feed. Patch `DRY IN` to replace the VCA leg. |
| Voltage processor lag | The sum of the two bipolar, scaled CV inputs |

Pitch and full-depth exponential FM use 1 V/oct. Envelope, follower, and clock outputs are unipolar up to 10 V. The oscillators nominally output ±5 V. For audio-rate filter modulation, patch any waveform output into **CUTOFF CV** and adjust the bipolar **CV AMT**.

## Build

Install the official [VCV Rack 2 SDK](https://vcvrack.com/downloads/) for your platform and the build tools it requires. Point `RACK_DIR` at the extracted SDK. The project builds and was tested with SDK 2.6.6.

```sh
make -j RACK_DIR=/absolute/path/to/Rack-SDK
make test RACK_DIR=/absolute/path/to/Rack-SDK
make dist RACK_DIR=/absolute/path/to/Rack-SDK
```

The package appears in `dist/`. The DSP tests cover pitch tracking, internal routes and input overrides, envelopes, sample and hold, the two filter modes, and the effects signal path.

Perry 2600 is an independent project. Filter and reverb voicings are designed to be playable approximations of a classic semi-modular instrument without circuit-level emulation. The module is licensed under [MIT](LICENSE).
