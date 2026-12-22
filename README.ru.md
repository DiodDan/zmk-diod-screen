# zmk-diod-screen

Вертикальный экран 32×128 для сплит-клавиатур на ZMK с OLED SSD1306 128×32. Батарейка нарисована тернистой рамкой с ромбами. На левой половине видны подключение, руна слоя и зажатые модификаторы, на правой логотип DIOD. При включении экран показывает анимацию прорастающих корней. Ещё есть лесной робот, статистика нажатий, скринсейвер, трещина на батарейке при низком заряде и анимация «Затмение».

![Загрузка](docs/boot.gif) &nbsp; ![Смена слоя](docs/layers.gif) &nbsp; ![Модификаторы](docs/mods.gif)

![Лесной робот](docs/robot.gif) &nbsp; ![Статистика](docs/stats.gif) &nbsp; ![Скринсейвер](docs/screensaver.gif) &nbsp; ![Затмение](docs/eclipse.gif)

![Все экраны, x4](docs/montage.png)

## Установка

В `config/west.yml`:

```yaml
  remotes:
    - name: diod
      url-base: https://github.com/DiodDan
  projects:
    - name: zmk-diod-screen
      remote: diod
      revision: v0.2.0
```

В `config/<клавиатура>.conf`:

```ini
CONFIG_ZMK_DISPLAY=y
CONFIG_ZMK_DISPLAY_STATUS_SCREEN_CUSTOM=y
CONFIG_DIOD_UI=y
```

Для более плавной анимации можно ускорить шину OLED в `.keymap` или `.overlay`:

```dts
&pro_micro_i2c { clock-frequency = <400000>; };
```

## Клавиши

Добавь поведение и повесь команды на любые клавиши:

```dts
#include <dt-bindings/zmk/diod.h>

/ { behaviors { diod: diod { compatible = "zmk,behavior-diod"; #binding-cells = <1>; }; }; };
```

| Привязка | |
|---|---|
| `&diod DIOD_MASCOT` | Показать или спрятать робота (левая половина), запоминается после перезагрузки |
| `&diod DIOD_STATS` | Открыть или закрыть статистику (левая половина) |
| `&diod DIOD_ECLIPSE` | Затмение на обеих половинах |

## Опции

| Опция | По умолчанию | |
|---|---|---|
| `CONFIG_DIOD_UI_WPM` | `y` | График скорости печати слева; при `n` вместо него зажатые модификаторы |
| `CONFIG_DIOD_UI_BOOT_ANIMATION` | `y` | Корни при включении |
| `CONFIG_DIOD_UI_ROTATE_90` | `n` | Перевернуть экран, если он вверх ногами |
| `CONFIG_DIOD_UI_SCREENSAVER_SEC` | `60` | Через сколько секунд без нажатий корни зарастают экран; меньше `CONFIG_ZMK_IDLE_TIMEOUT` |
| `CONFIG_DIOD_UI_LOW_BATTERY_LEVEL` | `15` | При каком заряде батарейка трескается и мигает |
| `CONFIG_DIOD_UI_MASCOT_DEFAULT_ON` | `y` | Робот виден, пока его не выключат |
| `CONFIG_DIOD_UI_STATS` | `y` | Считать нажатия; общее число пишется во флеш только в простое |

Проверено на Corne v3 с nice!nano v2 и ZMK v0.3. Работает вместе с [zmk-oowolf-lamp](https://github.com/DiodDan/zmk-oowolf-lamp): подсказка лампы рисуется поверх этого экрана.

Превью: `python3 tools/preview.py` (нужен компилятор C, для GIF ещё ffmpeg).

Лицензия MIT.
