# zmk-diod-screen

A vertical 32×128 status screen for ZMK split keyboards with a 128×32 SSD1306 OLED. The battery is drawn as a thorned frame with diamond cells. The left half shows the output, the layer sigil and the held modifiers. The right half shows the DIOD logo. On power-up the screen plays a roots boot animation.

[Русская версия](README.ru.md)

![Boot, left and right half](docs/boot.gif) &nbsp; ![Layer change](docs/layers.gif) &nbsp; ![Modifiers](docs/mods.gif)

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
      revision: v0.1.0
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

## Options

| Option | Default | |
|---|---|---|
| `CONFIG_DIOD_UI_WPM` | `y` | Typing speed graph on the left half; with `n` the held modifiers are shown instead |
| `CONFIG_DIOD_UI_BOOT_ANIMATION` | `y` | Roots on power-up |
| `CONFIG_DIOD_UI_ROTATE_90` | `n` | Turn the screen over if it shows upside down |

Tested on a Corne v3 with nice!nano v2 and ZMK v0.3. Works together with [zmk-oowolf-lamp](https://github.com/DiodDan/zmk-oowolf-lamp), whose lamp guide draws over this screen.

Previews: `python3 tools/preview.py` (needs a C compiler and ffmpeg for the GIFs).

MIT license.
