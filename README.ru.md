<p align="center">
  <a href="https://diodlab.xyz/corne/"><img src="docs/banner.webp" alt="В моей клавиатуре лес: чёрная сплит-клавиатура с бирюзовыми рунами и маленьким экраном на каждой половине"></a>
</p>

<h3 align="center">
  <a href="https://diodlab.xyz/corne/">Живое демо</a> &nbsp;·&nbsp; <a href="https://diodlab.xyz/corne/#setup">Собрать конфиг</a> &nbsp;·&nbsp; <a href="README.md">English</a>
</h3>

Модуль ZMK, который рисует вертикальный экран 32×128 на обеих половинах сплит-клавиатуры: батарейка, слои, лесной робот, статистика нажатий, скринсейвер и затмение.

<p align="center"><img src="docs/screens.gif" width="560" alt="Включение, слои, робот, статистика, скринсейвер и затмение"></p>

<details>
<summary><b>Установка</b></summary>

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
<summary><b>Клавиши</b></summary>

```dts
#include <dt-bindings/zmk/diod.h>

/ { behaviors { diod: diod { compatible = "zmk,behavior-diod"; #binding-cells = <1>; }; }; };
```

| Привязка | |
|---|---|
| `&diod DIOD_MASCOT` | Показать или спрятать робота; запоминается после перезагрузки |
| `&diod DIOD_STATS` | Открыть или закрыть статистику |
| `&diod DIOD_ECLIPSE` | Затмение на обеих половинах |

</details>

<details>
<summary><b>Опции</b></summary>

| Опция | По умолчанию | |
|---|---|---|
| `CONFIG_DIOD_UI_SCREENSAVER` | `y` | Корни зарастают экран в простое |
| `CONFIG_DIOD_UI_SCREENSAVER_SEC` | `60` | Через сколько секунд; меньше `CONFIG_ZMK_IDLE_TIMEOUT` |
| `CONFIG_DIOD_UI_LOW_BATTERY` | `y` | Батарейка трескается и мигает при низком заряде |
| `CONFIG_DIOD_UI_LOW_BATTERY_LEVEL` | `15` | Какой процент считать низким |
| `CONFIG_DIOD_UI_MASCOT` | `y` | Робот |
| `CONFIG_DIOD_UI_MASCOT_DEFAULT_ON` | `y` | Робот виден, пока его не выключат |
| `CONFIG_DIOD_UI_STATS` | `y` | Считать нажатия; общее число пишется во флеш только в простое |
| `CONFIG_DIOD_UI_WPM` | `y` | График скорости печати; при `n` вместо него зажатые модификаторы |
| `CONFIG_DIOD_UI_BOOT_ANIMATION` | `y` | Корни при включении |
| `CONFIG_DIOD_UI_ROTATE_90` | `n` | Если экран стоит вверх ногами |

Для более плавной анимации ускорь шину OLED в `.keymap`: `&pro_micro_i2c { clock-frequency = <400000>; };`

</details>

Проверено на Corne v3 с nice!nano v2, SSD1306 128×32 и ZMK v0.3. Работает вместе с [zmk-oowolf-lamp](https://github.com/DiodDan/zmk-oowolf-lamp). MIT.
