# zmk-diod-screen

Вертикальный экран 32×128 для сплит-клавиатур на ZMK с OLED SSD1306 128×32. Батарейка нарисована тернистой рамкой с ромбами. На левой половине видны подключение, руна слоя и зажатые модификаторы, на правой логотип DIOD. При включении экран показывает анимацию прорастающих корней.

![Загрузка](docs/boot.gif) &nbsp; ![Смена слоя](docs/layers.gif) &nbsp; ![Модификаторы](docs/mods.gif)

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
      revision: v0.1.0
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

## Опции

| Опция | По умолчанию | |
|---|---|---|
| `CONFIG_DIOD_UI_WPM` | `y` | График скорости печати слева; при `n` вместо него зажатые модификаторы |
| `CONFIG_DIOD_UI_BOOT_ANIMATION` | `y` | Корни при включении |
| `CONFIG_DIOD_UI_ROTATE_90` | `n` | Перевернуть экран, если он вверх ногами |

Проверено на Corne v3 с nice!nano v2 и ZMK v0.3. Работает вместе с [zmk-oowolf-lamp](https://github.com/DiodDan/zmk-oowolf-lamp): подсказка лампы рисуется поверх этого экрана.

Превью: `python3 tools/preview.py` (нужен компилятор C, для GIF ещё ffmpeg).

Лицензия MIT.
