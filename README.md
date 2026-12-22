<p align="center">
  <a href="https://diodlab.xyz/corne/"><img src="docs/banner.webp" alt="There is a forest in my keyboard: a black split keyboard painted with turquoise runes, a small screen on each half"></a>
</p>

<h3 align="center">
  <a href="https://diodlab.xyz/corne/">Live demo</a> &nbsp;·&nbsp; <a href="https://diodlab.xyz/corne/#setup">Build your config</a> &nbsp;·&nbsp; <a href="README.ru.md">Русский</a>
</h3>

A ZMK module that draws a vertical 32×128 status screen on both halves of a split keyboard: battery, layers, a forest robot, key press stats, a screensaver and an eclipse.

<p align="center"><img src="docs/screens.gif" width="560" alt="Power-up, layers, robot, stats, screensaver and eclipse"></p>

<details>
<summary><b>Install</b></summary>

```yaml
# config/west.yml
  remotes:
    - name: diod
      url-base: https://github.com/DiodDan
  projects:
    - name: zmk-diod-screen
      remote: diod
      revision: v0.2.0
```

```ini
# config/corne.conf
CONFIG_ZMK_DISPLAY=y
CONFIG_ZMK_DISPLAY_STATUS_SCREEN_CUSTOM=y
CONFIG_DIOD_UI=y
CONFIG_ZMK_IDLE_TIMEOUT=300000
```

</details>

<details>
<summary><b>Key bindings</b></summary>

```dts
#include <dt-bindings/zmk/diod.h>

/ { behaviors { diod: diod { compatible = "zmk,behavior-diod"; #binding-cells = <1>; }; }; };
```

| Binding | |
|---|---|
| `&diod DIOD_MASCOT` | Show or hide the robot; remembered across restarts |
| `&diod DIOD_STATS` | Open or close the statistics page |
| `&diod DIOD_ECLIPSE` | Play the eclipse on both halves |

</details>

<details>
<summary><b>Options</b></summary>

| Option | Default | |
|---|---|---|
| `CONFIG_DIOD_UI_SCREENSAVER` | `y` | Roots overgrow the screen when idle |
| `CONFIG_DIOD_UI_SCREENSAVER_SEC` | `60` | Seconds before they start; keep it under `CONFIG_ZMK_IDLE_TIMEOUT` |
| `CONFIG_DIOD_UI_LOW_BATTERY` | `y` | Battery cracks and blinks when low |
| `CONFIG_DIOD_UI_LOW_BATTERY_LEVEL` | `15` | Percentage that counts as low |
| `CONFIG_DIOD_UI_MASCOT` | `y` | The robot |
| `CONFIG_DIOD_UI_MASCOT_DEFAULT_ON` | `y` | Robot shown until first toggled |
| `CONFIG_DIOD_UI_STATS` | `y` | Count key presses; the total goes to flash only when idle |
| `CONFIG_DIOD_UI_WPM` | `y` | Typing speed graph; with `n` the held modifiers are shown instead |
| `CONFIG_DIOD_UI_BOOT_ANIMATION` | `y` | Roots on power-up |
| `CONFIG_DIOD_UI_ROTATE_90` | `n` | For a display mounted upside down |

For smoother animation, speed up the OLED bus in your `.keymap`: `&pro_micro_i2c { clock-frequency = <400000>; };`

</details>

Tested on a Corne v3 with nice!nano v2, 128×32 SSD1306 and ZMK v0.3. Works together with [zmk-oowolf-lamp](https://github.com/DiodDan/zmk-oowolf-lamp). MIT.
