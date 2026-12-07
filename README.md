# Perry 2600

Perry 2600 is a single 110 HP semi-modular synthesizer for VCV Rack 2, inspired by the ARP and Behringer 2600. Three oscillators, the filter, envelopes, VCA, and stereo output mixer sit above the keyboard controls and patchable utilities. Frequency and tuning use horizontal sliders. Levels and modulation use vertical faders.

[![Perry 2600 front panel in VCV Rack 2](docs/Perry2600.png)](docs/Perry2600.png)

## Install and play

Download the `v2.1.0` preview package for your platform from the table. [Release notes](https://github.com/MichaelAPerry/P2600/releases/tag/v2.1.0) · [SHA-256 checksums](https://raw.githubusercontent.com/MichaelAPerry/P2600/340b60545b4e5386eaa62bff7e5078ff3f591e86/v2.1.0/SHA256SUMS)

| Platform | Download | Folder inside the Rack user folder |
| --- | --- | --- |
| Linux x64 | [P2600-2.1.0-lin-x64.vcvplugin](https://raw.githubusercontent.com/MichaelAPerry/P2600/340b60545b4e5386eaa62bff7e5078ff3f591e86/v2.1.0/P2600-2.1.0-lin-x64.vcvplugin) | `plugins-lin-x64` |
| Windows x64 | [P2600-2.1.0-win-x64.vcvplugin](https://raw.githubusercontent.com/MichaelAPerry/P2600/340b60545b4e5386eaa62bff7e5078ff3f591e86/v2.1.0/P2600-2.1.0-win-x64.vcvplugin) | `plugins-win-x64` |

1. In Rack, choose **Help → Open user folder**.
2. Put the downloaded `.vcvplugin` file in the folder shown above. Rack extracts it on launch.
3. Restart Rack and search for **Perry 2600** in the module browser.

The Linux package requires glibc 2.35 or newer and was tested in Rack 2.6.6. The Windows package was cross-compiled and still needs a runtime test. For macOS, see the [source build instructions](#build-from-source). [Rack plugin installation guide](https://vcvrack.com/manual/Installing#Installing-plugins-not-available-on-the-VCV-Library)

### Play a note

1. Patch your MIDI-CV module or sequencer’s pitch CV to the **PITCH** input and its gate to the **GATE** input, both in Perry 2600’s lower-left keyboard section.
2. Patch Perry 2600’s **LEFT** and **RIGHT** outputs to your Rack **AUDIO** module.
3. Play a note. The default patch routes oscillator 1’s pulse through the filter and the ADSR-controlled VCA. For a drone, raise **BIAS** in the VCA section.

### Change the finish

Right-click a blank part of the module and choose **Panel finish → Black, Grey, or Blue**. The patch saves the finish for each instance. The filter’s **VCF** switch selects the 4012-style ladder or 4072-style cascade.

[![Black, Grey, and Blue finishes shown left to right](docs/PanelFinishes.png)](docs/PanelFinishes.png)

## Normalled routing

Each normalled input receives an internal signal until you plug in a cable. A patched input takes its signal from the cable, even at 0 V. Taking an output leaves its internal route connected.

| Section | Default connections and controls |
| --- | --- |
| Keyboard, portamento, and vibrato | **PITCH** feeds the oscillators. Turn on **GLIDE** or hold **MOM** to apply the **TIME** fader. Set **MONO/DUO** to duo to feed oscillators 2 and 3 from **UPPER**. The keyboard LFO has sine, pulse, and delayed sine outputs. **VIB** replaces the delayed sine as the vibrato source. **REPEAT** offers off, gate-held, and auto modes. **RETRIG** enables the keyboard section’s separate **TRIG** input in multiple-trigger mode. |
| Oscillators | Each **V/OCT** jack overrides its keyboard pitch. **AUD/LF** removes the keyboard normal in LF mode. **SYNC** on oscillators 2 and 3 hard-syncs them to oscillator 1. The FM and PWM input labels identify their internal sources, including sample and hold, noise, ADSR, the LFO, and other oscillators. |
| Filter | The six audio faders receive ring modulation, oscillator 1 pulse, oscillator 2 pulse, oscillator 3 saw, noise, and the preamp. **AUDIO IN** replaces that mix. The three CV faders receive keyboard CV, ADSR, and oscillator 2 sine. |
| Envelopes | The keyboard gate feeds both envelopes. The upper **GATE** jack overrides that gate for the ADSR and for the AR in keyboard mode. **KEY/CLK** selects the gate or the sample-and-hold clock for AR. **AR GATE** overrides either source. The upper **TRIG** jack retriggers envelopes whose gates are high. **MANUAL** opens both gates, and **TIME ×** selects ×0.5, ×1, or ×2 for each envelope. |
| VCA and stereo output | The filter and ring modulator feed the VCA. AR feeds its linear control, and ADSR feeds its exponential control. The output mixer combines filter and VCA audio and feeds pan and spring-style reverb. **L DIRECT** and **R DIRECT** replace the corresponding panned dry signals. **STEREO** carries left and right on Rack channels 1 and 2. |
| Preamp, ring modulator, and noise | The preamp offers ×10, ×100, and ×1000 ranges. It feeds the envelope follower unless **ENV IN** is patched. The ring modulator uses oscillator 1 saw and oscillator 2 sine, with DC or AC coupling. The noise **COLOR** fader runs from slow noise through pink-style noise to white noise. |
| Voltage processor and multiple | **INV 1** inverts the sum of inputs 1–4. Input 2 receives −10 V, and input 4 receives keyboard CV. **INV 2** inverts the sum of inputs 5 and 6, with +10 V normalled to input 6. **LAG** follows the envelope follower. The multiple copies all input channels to its three outputs. |
| Sample and hold and electronic switch | Sample and hold uses noise and the internal clock until you patch their inputs. The electronic switch alternates on rising edges of its clock. With **A IN** and **B IN** patched, **C OUT** carries the selected input. With **C IN** patched, the active **A OUT** or **B OUT** carries that signal. |

Pitch uses 1 V/oct. Envelope and clock outputs use 0–10 V, and oscillator outputs are nominally ±5 V. The voice reads channel 1 of polyphonic inputs. For duophony, supply a separate pitch CV to **UPPER**.

Patches saved in v2.0.0 keep their original internal routing. To switch an older instance to the wiring above, right-click and enable **Use classic 2600 routings**.

## Build from source

Extract the official VCV Rack 2 SDK for your platform and install its build tools. Perry 2600 was built against SDK 2.6.6. [Download the VCV Rack SDK](https://vcvrack.com/downloads/)

```sh
make -j RACK_DIR=/absolute/path/to/Rack-SDK
make test RACK_DIR=/absolute/path/to/Rack-SDK
make dist RACK_DIR=/absolute/path/to/Rack-SDK
```

Find the resulting `.vcvplugin` in `dist/`.

Perry 2600 is an independent project with an original panel, digitally modeled filters, and spring-style reverb. [MIT license](LICENSE)
