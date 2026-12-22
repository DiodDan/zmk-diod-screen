# zmk-diod-screen

A vertical 32×128 status screen for ZMK split keyboards with a 128×32 SSD1306 OLED. The battery is drawn as a thorned frame with diamond cells. The left half shows the output, the layer sigil and the held modifiers. The right half shows the DIOD logo. On power-up the screen plays a roots boot animation. Extras: a forest robot, a key press statistics page, a screensaver, a cracked battery when the charge is low, and the eclipse animation.

[Русская версия](README.ru.md)

![Boot, left and right half](docs/boot.gif) &nbsp; ![Layer change](docs/layers.gif) &nbsp; ![Modifiers](docs/mods.gif)

![Forest robot](docs/robot.gif) &nbsp; ![Statistics](docs/stats.gif) &nbsp; ![Screensaver](docs/screensaver.gif) &nbsp; ![Eclipse](docs/eclipse.gif)

![All screens, 4x](docs/montage.png)

## Install

`config/west.yml`:

```yaml
  remotes:
    - name: diod
      url-base: https://github.com/DiodDan
  projects:
    - name: zmk-diod-screen
      remote: diod
      revision: v0.2.0
```

`config/<keyboard>.conf`:

```ini
CONFIG_ZMK_DISPLAY=y
CONFIG_ZMK_DISPLAY_STATUS_SCREEN_CUSTOM=y
CONFIG_DIOD_UI=y
```

Optional: a faster OLED bus in your `.keymap` or `.overlay`, for smoother animation:

```dts
&pro_micro_i2c { clock-frequency = <400000>; };
```

## Keys

Add the behavior and bind its commands anywhere in the keymap:

```dts
#include <dt-bindings/zmk/diod.h>

/ { behaviors { diod: diod { compatible = "zmk,behavior-diod"; #binding-cells = <1>; }; }; };
```

| Binding | |
|---|---|
| `&diod DIOD_MASCOT` | Show or hide the forest robot (left half). Remembered across restarts |
| `&diod DIOD_STATS` | Open or close the statistics page (left half) |
| `&diod DIOD_ECLIPSE` | Play the eclipse on both halves |

## Options

| Option | Default | |
|---|---|---|
| `CONFIG_DIOD_UI_WPM` | `y` | Typing speed graph on the left half; with `n` the held modifiers are shown instead |
| `CONFIG_DIOD_UI_BOOT_ANIMATION` | `y` | Roots on power-up |
| `CONFIG_DIOD_UI_ROTATE_90` | `n` | Turn the screen over if it shows upside down |
| `CONFIG_DIOD_UI_SCREENSAVER_SEC` | `60` | Idle seconds before roots overgrow the screen; keep it under `CONFIG_ZMK_IDLE_TIMEOUT` |
| `CONFIG_DIOD_UI_LOW_BATTERY_LEVEL` | `15` | Battery cracks and blinks at or below this percentage |
| `CONFIG_DIOD_UI_MASCOT_DEFAULT_ON` | `y` | Robot shown until first toggled |
| `CONFIG_DIOD_UI_STATS` | `y` | Count presses; the total is saved to flash only when the keyboard goes idle |

Tested on a Corne v3 with nice!nano v2 and ZMK v0.3. Works together with [zmk-oowolf-lamp](https://github.com/DiodDan/zmk-oowolf-lamp), whose lamp guide draws over this screen.

Previews: `python3 tools/preview.py` (needs a C compiler and ffmpeg for the GIFs).

MIT license.
