# LightFeather UI
> **Версия 1.0.0** · [CHANGELOG](CHANGELOG.md) · [Лицензия MIT](LICENSE) · [Релизы](https://github.com/LightFeatherGame/lightfeather-ui/releases)

[![Build](https://github.com/LightFeatherGame/lightfeather-ui/actions/workflows/build.yml/badge.svg)](https://github.com/LightFeatherGame/lightfeather-ui/actions/workflows/build.yml)

Immediate-mode UI library for **LightFeather Engine**. Renderer-agnostic: widgets paint through a tiny `Canvas` interface (axis-aligned rectangles), and text is rendered with the library's own vector stroke font and software anti-aliased rasterizer. Depends on `lightfeather-input` for mouse state and `lightfeather-renderer` for `Color`.

## Возможности
- **Canvas-абстракция**: `Rect`, `CreateTexture`, `UpdateTexture`, `TexturedRect` + `Width/Height`. Готовый `RendererCanvas` работает поверх `lightfeather::Renderer`, тесты используют mock.
- **Собственный шрифт**: `Font` — векторный штриховой шрифт проекта. Глифы описаны отрезками на сетке с высотой 6 единиц (`GlyphSpec`), библиотека сама растеризует их: расстояние от центра пикселя до ближайшего штриха → антиалиасенный coverage, пакует глифы в атлас 1024x1024 и стримит новые через `UpdateTexture`. Никаких системных шрифтов и GDI. Покрытие: ASCII (буквы/цифры/пунктуация), lowercase через uppercase, UTF-8-декодирование, переносы строк; неизвестные символы рисуются как `?`.
- **Виджеты**: `Button`, `MenuItem`, `Checkbox`, `SliderFloat`, `SliderInt`, `ProgressBar`, `Label`, `LabelDim`, `Separator`, `Panel`.
- **Навигация**: `NavState { up, down, left, right, accept, cancel }` передаёт игра (клавиши/геймпад), библиотека не зависит от action id. Фокус перемещается вверх/вниз, слайдеры меняются влево/вправо.
- **Мышь**: наведение и клик ЛКМ работают автоматически через `lightfeather::Input`.
- **Layout**: вертикальная колонка (`BeginColumn`) и ряды (`BeginRow(x, y, width, cells)`).
- **Клиппинг и скролл**: `PushClip`/`PopClip` (scissor в рендерере), `BeginScroll(id, height)`/`EndScroll` с колесом мыши и автопрокруткой к фокусу; позиции скроллов сохраняются по id (`ScrollOffset`, `ResetScroll`).
- **Дополнительные виджеты**: `Toggle` (переключатель) и `TextInput` (редактируемое поле, читает текстовый буфер `lightfeather-input`, пока в фокусе).
- **Виджеты**: `Tabs` (сегментированный таб-бар, влево/вправо/принятие), `Dropdown` (заголовок + встроенный раскрывающийся список), `Tooltip` (подсказка у мыши для последнего hovered-элемента), `BeginModal(width, height)` / `EndModal` (затемнение экрана + центрированная панель + колонка внутри).
- **«Игровой» хром**: неоновые рамки элементов, градиентная заливка фокуса с пульсацией и движущимся бликом (`SetTime`), «дышащие» угловые скобки и свечение панели, тень и внутренний hairline. Новые поля `Theme`: `itemFill`, `itemBorder`, `glow`, `shadow`, `pulseSpeed`.
- **Тема**: `Theme` (цвета, отступы, высота элемента, размер шрифта) настраивается; в рантайме доступны `SetItemHeight`, `SetSpacing`, `SetPadding`.
- **Гибкость**: `Align` (Left/Center/Right) для `Label`/`Button`, `Indent`/`Unindent`, `SetEnabled` (disabled-виджеты не активируются и не берут фокус), `IsItemHovered`/`IsItemFocused` для своих виджетов.
- **Производительность**: текст собирается в батчи по 64 глифа и уходит в Canvas одним вызовом `TexturedRects` (одна виртуальная функция на строку вместо одной на глиф); ASCII-глифы кэшируются в плоском массиве указателей.
- **Метрики текста**: `TextWidth`/`TextHeight` для центрирования и выравнивания; параметры шрифта и атласа заданы именованными константами в `include/lightfeather_ui.h` и `src/lightfeather_font.cpp`, геометрия хрома — в `src/lightfeather_ui.cpp`.

## Пример
```cpp
#include "lightfeather_ui.h"

struct RendererCanvas : lightfeather::ui::Canvas {
    lightfeather::Renderer& r;
    explicit RendererCanvas(lightfeather::Renderer& renderer) : r(renderer) {}
    void Rect(float x, float y, float w, float h, const lightfeather::Color& c) override {
        r.DrawRect(x, y, w, h, c);
    }
    int Width() const override { return r.Width(); }
    int Height() const override { return r.Height(); }
};

RendererCanvas canvas(renderer);
lightfeather::ui::Ui ui(input, canvas);
ui.BeginColumn(100, 100, 400);
ui.BeginFrame(nav);          // nav from your own bindings
if (ui.Button("START"))     { /* ... */ }
bool vsync = true;
ui.Checkbox("VSYNC", vsync);
float volume = 0.8f;
ui.SliderFloat("VOLUME", volume, 0.0f, 1.0f);
ui.EndFrame();
```

## Сборка
```powershell
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build
```
