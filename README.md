# Whitlock

A library séance display, set up for a Christmas re-run: a hollow 3D-printed mask that murmurs to itself and watches with candle-glow eyes, and starts breathing when someone comes close. It runs on one ESP32-S2 with no internet connection, no SD card and nothing that moves.

![Chip](https://img.shields.io/badge/chip-ESP32--S2-blue)
![Build](https://img.shields.io/badge/build-PlatformIO-orange)
![Framework](https://img.shields.io/badge/framework-Arduino-green)
![Power](https://img.shields.io/badge/power-USB%20mains%205V-lightgrey)

- **It breathes when you come near.** Under 120 cm the murmur cuts out and breathing fades in, fairly calm at first and building over a minute to quick, high, laboured breaths
- **Sometimes it speaks as you go.** After a visit of 3+ seconds, 2 times in 3, one of two recorded lines plays: "help me" or "come back"
- **The murmur is synthesised on the chip.** A crowd of whisperers that never loops, with no audio files and no flash used
- **Candle-glow eyes.** A gentle flicker that stays smooth and amber at the dim end. When you come near, the eyes turn a little redder and swell with each breath
- **Self-contained.** One speaker inside the mask, powered by a USB mains charger
- **Calibrate from your phone.** The board makes its own Wi-Fi network with a page for setting the trigger distances and the volume

This is the firmware and build notes for one installation, shared as-is. The story it tells: the mask is Whitlock, a 1926 borrower who never returned *Catalogue of Persons, Vol. II* (027.8 WHI), and the murmur is the collected borrowers.

## Quick Start

You need the parts below, [PlatformIO](https://platformio.org/) and a USB cable. Developed on Fedora Linux. PlatformIO also runs on macOS and Windows, but that hasn't been tried here.

**1. Gather the parts**

| Part | Notes |
|---|---|
| ESP32-S2-DevKitM-1 | 4 MB flash. Its onboard RGB LED (GPIO18) is unused: the firmware holds that pin low |
| WS2812 strip, 8 LEDs | 4 per eye, inside the hollow back of the mask |
| HC-SR04 ultrasonic | in the base, aimed straight out |
| PAM8302 amp module + bone-conduction transducer | inside the mask |
| USB mains charger (USB-C PD) | the only power source |
| USB-C PD trigger board (CH224K) | **all three switches off = 5 V**, check with a multimeter |
| Passives | 2 x 110 ohm (strip data), 3 x 2.2k (echo divider), 100 nF "104" ceramic (audio coupling), 470 uF + 100 nF across the strip, 100 uF + 100 nF across the amp |
| A master switch | in the 5 V feed |

**2. Install PlatformIO**

Either the VS Code extension or the CLI. The first build downloads the toolchain, which takes a few minutes. On Linux, let your user open the serial port, then log out and back in:

```bash
sudo usermod -aG dialout $USER
```

**3. Get the code**

```bash
git clone https://github.com/AdyanshSahai/whitlock-seance.git
cd whitlock-seance
```

**4. Build the hardware**

Follow [Wiring](#wiring). Test it on the bench before it goes in the mask.

**5. Change the audio (optional)**

The repo already builds with its audio in place. To use your own two lines, save them in `audio/reaction/` (see [Audio](#audio)), then:

```bash
python3 tools/wav2c.py
```

**6. Set the flags and knobs**

In [src/config.h](src/config.h), set `DEBUG_LOG` to `0` (no serial chatter) and `TEST_MODE` to `0`. Change `AP_PASSWORD` too, since the default is public. `CANDLE_BRIGHTNESS` at the top of the file is the one to adjust once the strip is in the mask.

**7. Upload**

With the **master switch off** and USB from the computer only:

```bash
pio run -t upload
```

Then switch the mains supply on. To watch it work, set `DEBUG_LOG 1` and run `pio device monitor`: each line shows the distance, whether someone is near and the sensor counters.

**8. Calibrate on site**

Set the trigger distances and the volume from your phone (see [Phone Page](#phone-page)).

## How It Works

An ultrasonic median distance (the middle of the last five pings) decides one thing: is someone near? That logic is [src/presence.h](src/presence.h), plain C++ with no hardware in it, so it is tested on a PC (see [Tools](#tools)).

- **Eyes** ([src/eyes.cpp](src/eyes.cpp)): a candle flicker computed in floating point and written to the strip 200 times a second, with error-diffusion dithering so the dimmest levels keep their colour. While someone is near, the brightness follows the loudness of the audio instead, so it stays in step with the breathing.
- **Audio** ([src/audio.cpp](src/audio.cpp)): one voice on the DAC, driven by an 8 kHz timer interrupt. It plays the murmur, rendered ahead into a small buffer by [src/murmur.cpp](src/murmur.cpp), the breathing loop or one of the spoken lines.
- **The breathing and lines** are 8-bit 8 kHz audio stored as C arrays in the app image.
- **Kept off the audio's back**: the ultrasonic echo is timed in an interrupt, and the LED strip goes out through the chip's RMT hardware, so neither holds up the 8 kHz audio.

| File | What it does |
|---|---|
| [src/main.cpp](src/main.cpp) | the loop: murmur, breathing, arrivals and departures |
| [src/presence.h](src/presence.h) | near / away detection, the line gate and the line picker |
| [src/eyes.cpp](src/eyes.cpp) | candle flicker, breathing swell and dithering |
| [src/audio.cpp](src/audio.cpp), [src/murmur.cpp](src/murmur.cpp) | the audio engine and the murmur synth |
| [src/sensors.cpp](src/sensors.cpp) | ultrasonic |
| [src/calibration.cpp](src/calibration.cpp) | the access point, the page's requests and the saved settings |
| [src/calibration_page.h](src/calibration_page.h) | the phone page itself |
| [src/config.h](src/config.h) | every tunable, in one place |

## Wiring

![Schematic](docs/schematic.png)

The same drawing as a vector file is in [docs/schematic.svg](docs/schematic.svg). Pins are the GPIO numbers printed on the board's headers.

| Header | GPIO | Signal | Wiring |
|---|---|---|---|
| J1 (3V3 / 5V side) | 17 | audio out (DAC1) | -> 100 nF -> PAM8302 IN+ (IN- to GND) |
| | 11 | amp shutdown | direct to the PAM8302 SD pin |
| | 4 | LED strip data | -> 2 x 110 ohm in series -> strip DIN |
| J3 (RST side) | 39 | HC-SR04 TRIG | straight to TRIG |
| | 40 | HC-SR04 ECHO | ECHO -> 2.2k -> node (to GPIO40); node -> 2.2k -> 2.2k -> GND |

**Power:** USB mains charger -> USB-PD board (all three switches off = 5 V) -> master switch -> a +5 V rail and a GND rail. Strip, HC-SR04 and amp take their power from the rails; the board's 5 V pin joins the same rail.

- Decoupling: 470 uF across the strip's 5 V and GND; 100 uF + 100 nF across the amp's VIN and GND, close to its pins.
- The PAM8302 module's own pot is the volume. Start it fully down.
- Do not ground either speaker lead: the amp drives the speaker between OUT+ and OUT-.
- Flash with the master switch **off** and USB from the computer only. Never have both power sources connected at once.
- GPIO39 and GPIO40 are the chip's JTAG pins, used here as plain GPIO.

## Using It

| Situation | Sound | Eyes |
|---|---|---|
| Nobody near | murmur in stretches of 20-60 s with 10-40 s gaps | warm yellow candle flicker |
| Someone under 120 cm | murmur cuts out (0.3 s), breathing fades in (1 s) and loops | shift slightly redder over 1 s and swell with each breath |

- **Crescendo:** every visit starts with fairly calm breathing that builds, faster and higher, until it peaks after about 60 s and stays there.
- **Staying near:** they count as near until they are beyond 135 cm (120 + 15 cm of hysteresis).
- **Leaving:** once they have been beyond 135 cm for 1.5 s, the breathing fades out over 1 s. The murmur returns after its usual random gap.
- **Leave line:** if they were near for at least 3 s, there is a 2 in 3 chance of one line. The two take turns. After a line plays, no other plays for 3 minutes.

## Phone Page

The mask makes its own Wi-Fi network, with one page for on-site setup. No computer or internet is needed.

1. Power the mask and join the Wi-Fi network **Whitlock** (password `borrower027`, set in [src/config.h](src/config.h)).
2. Open `http://192.168.4.1`. If the phone complains that the network has no internet, stay connected.

The page shows the live distance and whether someone counts as near.

**Volume.** The slider applies as soon as you let go, and is saved. The amp's own pot still sets the loudest it can go.

**Trigger distances.**

1. Stand where the mask should notice you and tap **use the live distance** under the first box.
2. Step back to where it should let go and do the same for the second box. It must be at least 5 cm further than the first.
3. Tap **save**.

Between the two distances nothing changes: the mask stays as it was, so someone standing on the edge doesn't flip it back and forth (hysteresis). Saved distances survive power cycles and override `NEAR_CM` and `NEAR_HYST_CM`. **Restore defaults** removes them. Test mode and the install each keep their own; the volume is shared.

## Audio

The **murmur is synthesised** on the chip. Each whisperer has its own pitch, vocal-tract size, speed and breathiness, with vowel-like filters that glide between syllables, sentence-sized phrases, short breaths and the odd hissy consonant. To hear a render before flashing:

```bash
g++ -O2 -std=c++17 -Isrc tools/murmur_preview.cpp src/murmur.cpp -o /tmp/murmur_preview
/tmp/murmur_preview docs/murmur_preview.wav 40 6      # file, seconds, voices
```

[docs/murmur_preview.wav](docs/murmur_preview.wav) is a 40 s render with 6 voices.

**Breathing** is rendered on a PC by [tools/breath_preview.cpp](tools/breath_preview.cpp) into [docs/breathing.wav](docs/breathing.wav): a 60 s crescendo, then a stretch that loops with a short crossfade. The pace and pitch settings are at the top of the file.

```bash
g++ -O2 -std=c++17 tools/breath_preview.cpp -o /tmp/breath_preview
/tmp/breath_preview docs/breathing.wav
```

**Leave lines** are your own recordings: `save_me.wav` ("help me") and `come_back.wav` in `audio/reaction/`. Any PCM WAV works; silence at either end is trimmed.

After changing either, rebuild the arrays:

```bash
python3 tools/wav2c.py          # writes src/audio_data.cpp
```

## Configuration

Everything is in [src/config.h](src/config.h). The first six are at the top of the file, for tuning on site.

| Key | Default | What it does |
|---|---|---|
| `CANDLE_BRIGHTNESS` | `120` | eye brightness (0-255 on the red channel). Lower if it's too bright |
| `NEAR_CM` | `120` (`10` in test mode) | closer than this means someone is near |
| `NEAR_HYST_CM` | `15` | extra distance needed to count as having moved away |
| `LINE_CHANCE_PLAYS`, `LINE_CHANCE_OUT_OF` | `2`, `3` | a leave line plays on 2 out of 3 departures |
| `LINE_COOLDOWN_MS` | `180000` | minimum gap between two leave lines |
| `AP_SSID`, `AP_PASSWORD` | `Whitlock`, `borrower027` | the phone page's network. Change the password before the install |
| `DEFAULT_VOLUME_PERCENT` | `100` | volume until one is saved from the phone page |
| `TEST_MODE` | `1` | shortens the range to 10 cm, the murmur gaps and the line cooldown for bench testing. **Set to `0` for the install** |
| `DEBUG_LOG` | `1` | serial status every 2 s. Set to `0` for the install |
| `GONE_MS`, `MIN_VISIT_MS` | `1500`, `3000` | how long away counts as gone, and the shortest visit that can get a line |
| `MURMUR_CUT_MS` | `300` | how fast the murmur cuts out when someone comes near |
| `BREATH_FADE_IN_MS`, `BREATH_FADE_OUT_MS` | `1000`, `1000` | breathing fades |
| `EYE_FAR_G`, `EYE_FAR_B` / `EYE_NEAR_G`, `EYE_NEAR_B` | `90`, `15` / `65`, `8` | green and blue next to red 255: lower is redder |
| `BREATH_EYE_LOW`, `BREATH_EYE_HIGH` | `0.50`, `0.70` | eye level between breaths and on the loudest breath |
| `MURMUR_VOICES` | `4` | whisperers in the murmur, 1-8 |
| `CANDLE_LO`, `CANDLE_HI`, `CANDLE_FLOOR` | `0.52`, `0.66`, `0.45` | the candle's range, and how low its deepest dip goes |

## Tools

| Tool | What it does |
|---|---|
| `tools/wav2c.py` | converts the breathing and the two lines to the C arrays in `src/audio_data.cpp` |
| `tools/breath_preview.cpp` | renders the breathing crescendo |
| `tools/murmur_preview.cpp` | renders the on-chip murmur to a WAV on your PC, with level and spectrum stats |
| `tools/presence_test.cpp` | tests the near / away and leave-line logic on a PC |
| `tools/murmur_lab.py` | an offline murmur generator (needs numpy) for trying ideas by ear. Renders go in `docs/murmur_ideas/` |

To run the logic tests:

```bash
g++ -std=c++17 -Isrc tools/presence_test.cpp -o /tmp/presence_test && /tmp/presence_test
```

The `inspiration/` folder holds an alternative murmur generator script and sample renders, kept as a reference.

## Updating

```bash
cd whitlock-seance
git pull
```

Then rebuild and upload with the master switch off and USB from the computer only (`pio run -t upload`). If you changed audio, run `python3 tools/wav2c.py` first.

## Taking It Down

Switch the master switch off and unplug the USB-C supply. There's nothing to uninstall: the firmware stays in flash and starts again the next time it gets power. To wipe it, run:

```bash
pio run -t erase
```

## Known Issues

- The defaults are bench settings (`TEST_MODE 1`, `DEBUG_LOG 1`). Set both to `0` before it goes live.
- A wall or table closer than the "gone" distance (135 cm by default) can leave the mask breathing all the time. Check that the live distance reads well beyond it with nobody there, and re-aim if it doesn't.
- The audio is 8 kHz and 8-bit, which is lo-fi by design.
- The murmur is tuned by ear and by spectrum numbers, with one set of constants for all voices. The knobs are at the top of [src/murmur.cpp](src/murmur.cpp).
- There is no battery monitoring. It is meant to run from a USB mains charger.

## Troubleshooting

| Problem | Fix |
|---|---|
| Upload says "permission denied" or can't find the port | Add yourself to the `dialout` group (step 2), log out and back in. The port can change between `ttyUSB0` and `ttyUSB1` after a replug. |
| Upload can't connect | Hold **BOOT**, tap **RST**, release BOOT, then upload again. |
| "Could not exclusively lock port" | Another monitor, or an earlier "upload and monitor" task, still has the port. Close it first. |
| `echoes=0` and `timeouts` climbing in the log | The ultrasonic isn't getting 5 V, or TRIG/ECHO are wrong. Check the sensor's VCC, the divider, and that TRIG is on GPIO39 and ECHO on GPIO40. |
| `d=` stuck near a small number with nobody there | The sensor is seeing the table or a wall. Re-aim it. |
| No sound | With nobody near, the murmur has silent gaps of up to 40 s. Check the volume slider, then that the amp's VIN has 5 V, SD goes to GPIO11, the 100 nF cap's joints are good, and the module's pot isn't fully down. |
| No **Whitlock** network | Check the board has power. With `DEBUG_LOG 1`, the serial log prints `calibration: join` at start-up. |
| Eyes dead or flickering colours | Check the strip's 5 V and GND, the 2 x 110 ohm on its data line, and that the common GND is joined. |
| Board resets or behaves oddly when flashing | Master switch off, then USB from the computer only. Never both at once. |

## Planned Updates

- Port the character of the best offline murmur renders (the overlapping, clearly distinct speakers) into the on-chip synth.
- Tune the volume and trigger distances in the actual room.
- A demo clip or photos of the finished build.

## Safety

The USB-PD trigger board can request up to 20 V from the charger. Leave all three of its switches off (5 V) and measure its output before connecting anything to the rail. The strip, amp and sensors are all 5 V parts.

## Credits

Built on [PlatformIO](https://platformio.org/) with the [pioarduino](https://github.com/pioarduino/platform-espressif32) Arduino-ESP32 platform, and [FastLED](https://github.com/FastLED/FastLED) for the LED output.

## License

No license has been chosen yet.
