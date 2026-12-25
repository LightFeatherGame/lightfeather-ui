# Changelog

All notable changes to this project are documented in this file.
Format based on [Keep a Changelog](https://keepachangelog.com/ru/1.1.0/),
versioning follows [Semantic Versioning](https://semver.org/lang/ru/).

## [1.0.0] - 2026-12-24

### Добавлено
- `Canvas`/`RendererCanvas` — рендерер-независимая абстракция рисования; nearest-neighbor/линейный Atlas и текстурированные квады.
- Собственный векторный штриховой `Font` с софтверным AA-растеризатором (расстояние до штриха → coverage) и текстурным атласом 1024x1024; без системных шрифтов и GDI.
- Виджеты: `Button`, `MenuItem`, `Checkbox`, `SliderFloat`, `SliderInt`, `ProgressBar`, `Label`, `Separator`, `Panel`, `Toggle`, `TextInput`, `Tabs`, `Dropdown`, `Tooltip`, модальные окна.
- Навигация `NavState`, управление мышью, `BeginColumn`/`BeginRow`, `PushClip`/`BeginScroll`, настраиваемая `Theme`, выравнивание, отступы, disabled-состояние.
- «Игровой» хром: неоновое свечение, градиентный фокус с пульсацией и бликом (`SetTime`), дышащие угловые скобки, тень и hairline; self-test `tests/ui_test.cpp`.

### Изменено
- Батчинг текста по 64 глифа, ASCII fast cache, метрики `TextWidth`/`TextHeight`; параметры шрифта, темы и хрома вынесены в именованные константы.
- Единая версия `1.0.0` в коде, CMake и документации.
