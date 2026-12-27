# Монітор заряду Attack Shark R5 Ultra (Linux)

> **Мова:** [English (базова)](README.md) | Українська

Легкий застосунок, написаний на мові **[Blood](https://blood-lang.org/)**, для відображення заряду бездротової мишки **Attack Shark R5 Ultra** (`373e:0047`) у системному треї та терміналі на Linux (Arch Linux, Wayland/Hyprland, KDE, GNOME, XFCE та інших дистрибутивах).

![Приклад іконки Attack Shark R5 Ultra в треї](assets/tray-preview.png)

## Можливості

- **Іконка в системному треї (`--tray`)**:
  - Чисто біла кастомна іконка: силует мишки з горизонтальною капсулою батареї в стилі Android 17 (Material 3 Expressive) справа знизу.
  - 8 рівнів заповнення батареї, індикатор заряджання (блискавка) та режим сну (`zZ`).
  - Підказка при наведенні та меню трею з точним відсотком і станом мишки (як на скріншоті вище).
  - **Захист від дублікатів**: використовує `flock` (`$XDG_RUNTIME_DIR/r5-battery-tray.lock`), тому одночасно може працювати лише один екземпляр у треї.
  - **Коректна робота під час 15-секундного сну та старту ПК**: ігнорує несинхронізовані `0%`-відповіді донгла та запам'ятовує останній відомий заряд (у пам'яті та в `~/.cache/r5-battery/last_charge`), тому в режимі простою не показує «вимкнена/зламана».
- **Режими CLI та статус-барів**:
  - Одноразова перевірка заряду з прогрес-баром
  - `--watch` / `-w`: безперервний моніторинг у терміналі
  - `--json`: вивід у форматі JSON для скриптів
  - `--waybar`: готовий JSON для кастомного модуля Waybar
  - `--raw`: сирий 65-байтний hex-дамп HID feature report

## Технології та залежності

- **[Blood](https://blood-lang.org/)** (`0.0.24`) — уся основна логіка: пошук пристрою в `/sys/class/hidraw`, розбір HID-пакетів, CLI, кешування та генерація SVG-іконок.
- **Невеликі C11 FFI-хелпери** (`c_src/`):
  - `hidraw_helper.c` — виклики Linux `ioctl` (`HIDIOCSFEATURE` / `HIDIOCGFEATURE` через `<linux/hidraw.h>`).
  - `tray_helper.c` — динамічне підключення через `dlopen` до `libayatana-appindicator3` (або `libappindicator3`), `libgtk-3`, `libgobject-2.0`, `libcairo` та `librsvg-2`, а також блокування єдиного екземпляра через `flock` (без потреби в GTK-заголовках під час компіляції).

## Швидкий старт (готовий бінарник)

1. Завантажте готовий самодостатній файл `r5-battery` зі сторінки [останнього релізу](../../releases/latest) (зібраний під `x86_64` Linux, лінкується лише до `libc.so.6`).
2. Зробіть файл виконуваним і покладіть у зручне місце (наприклад, `~/.config/hypr/custom/r5-battery` або `~/.local/bin/r5-battery`):
   ```bash
   chmod +x r5-battery
   ```
3. Одноразово додайте `udev`-правило для доступу без `root`:
   ```bash
   ./install-udev.sh
   ```
   *(Якщо права не оновились одразу — перепідключіть 2.4GHz USB-ресивер.)*
4. Встановіть системні бібліотеки для `--tray` (на Arch Linux):
   ```bash
   sudo pacman -S libayatana-appindicator gtk3 librsvg cairo
   ```

## Збірка з вихідного коду

### Вимоги

- `blood` (`0.0.24+`)
- `clang` (`16+`) та заголовки ядра Linux (`linux-api-headers` на Arch Linux)
- Для запуску трею (`--tray`): `libayatana-appindicator` (або `libappindicator-gtk3`), `gtk3`, `librsvg` та `cairo` (опційно, для чіткого рендеру 64×64 PNG; без них використовується SVG)

```bash
blood check
blood test
blood build r5_battery.main -o r5-battery

# Опційно: встановити бінарник у PATH
install -Dm755 r5-battery ~/.local/bin/r5-battery
```

## Використання

```bash
# Запуск у системному треї (основний режим)
r5-battery --tray

# Одноразова перевірка в терміналі
r5-battery

# Живий моніторинг у терміналі (оновлення кожні 2с)
r5-battery --watch
r5-battery --watch --interval 5000

# Вивід у JSON
r5-battery --json

# Вивід для Waybar
r5-battery --waybar
```

## Автозапуск у Hyprland (конфіг на Lua)

Застосунок не стартує сам по собі разом із системою — його потрібно додати в автозапуск вашої сесії Hyprland.

Якщо у вас конфіг Hyprland на Lua (`hyprlua` / `dots-hyprland`) і файл `r5-battery` лежить у `~/.config/hypr/custom/r5-battery`, додайте у `~/.config/hypr/custom/execs.lua`:

```lua
hl.on("hyprland.start", function()
    hl.exec_cmd("$HOME/.config/hypr/custom/r5-battery --tray")
end)
```

*(Якщо ви поклали бінарник у `$PATH`, наприклад `~/.local/bin/r5-battery`, можна просто написати `hl.exec_cmd("r5-battery --tray")`.)*

### Альтернатива: XDG Autostart (`.desktop`)

```bash
install -Dm644 r5-battery-tray.desktop ~/.config/autostart/r5-battery-tray.desktop
```

## Підтримувані пристрої

Наразі підтримується **Attack Shark R5 Ultra** (`373e:0047`, 2.4GHz-ресивер) через 64-байтний vendor feature report (`0x83`). Споріднені моделі на тому ж OEM-протоколі `0x83` (деякі мишки Attack Shark / Lamzu / WLmouse) можна додати, вказавши їхні `VID:PID` у `hid.blood` та `70-attackshark-r5-ultra.rules`.

## Ліцензія

Код поширюється за ліцензією [MIT](LICENSE) — © 2026 N0bra1n. Можна вільно використовувати, змінювати та поширювати за умови збереження вказівки авторства.
