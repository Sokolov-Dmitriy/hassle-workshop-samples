# Пример 05: Навигатор и координаты (`sample.compass`)

Демонстрирует отслеживание координат игрока (`position_subscribe`), динамическую переподписку с новыми порогами через `unsubscribe`, хранение метки в `prefs` и форматирование с библиотекой `fmt`.

## Какие функции SDK показаны
- `position_subscribe` (`x, y, z, interior`, `min_interval_ms`, `min_dist`)
- `unsubscribe` (переподписка при изменении слайдеров в реальном времени)
- `ui_page_register`, `ui_page_show`, `ui_page_hide`, `ui_page_eval`, `ui_page_set_options` (`WS_PAGE_OPT_NONE`)
- `settings_add_toggle`, `settings_add_slider`, `settings_add_button`, `settings_on_event`
- `prefs_get_num`, `prefs_set_num`, `prefs_remove`

## Проверка в игре
1. При движении в мире в левом углу (под плашкой примера 02) обновляются координаты `XYZ`, интерьер и пройденный путь.
2. Введите `/ws_sample_compass_mark` или нажмите **Запомнить текущую точку** во вкладке **МОДЫ** — виджет покажет дистанцию и направление до метки.
3. Измените слайдеры интервала и минимального сдвига — плагин переподпишется с новыми параметрами.
