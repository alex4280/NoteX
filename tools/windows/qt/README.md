# Изменения Qt для NoteX

Патчи в этой папке предназначены для исходников
[Qt Base 6.8.3](https://download.qt.io/archive/qt/6.8/6.8.3/submodules/).
Модуль Qt SVG собирается без изменений. Подготовка и сборка описаны
в [основной инструкции](../../../README.md#сборка).

## Порядок применения

Скрипт [build-text-qt.ps1](build-text-qt.ps1) проверяет SHA-256 исходных архивов
и применяет изменения в следующем порядке.

1. [Контраст текста](qtbase-6.8.3-text-contrast.patch) — коррекция покрытия глифов.
2. [Смешивание](qtbase-6.8.3-text-blending.patch) — расчёт цвета текста с учётом фона.
3. [Растеризация](qtbase-6.8.3-gray-text-raster.patch) — обработка полутонов серых масок.
4. [Режимы Windows](qtbase-6.8.3-windows-text-modes.patch) — выбор между серым
   сглаживанием FreeType и DirectWrite и субпиксельным режимом LCD.
5. [Разметка документа](qtbase-6.8.3-incremental-layout.patch) — обновление
   разметки после локальных изменений текста.
6. [Отложенная разметка](qtbase-6.8.3-lazy-blocks.patch) — обработка ранних правок
   и остановка таймеров при отключении разметки.

Чтобы только скачать и подготовить исходники без компиляции, из корня проекта
выполните команду в PowerShell 7.

```powershell
pwsh -NoProfile -File .\tools\windows\qt\build-text-qt.ps1 -Configuration Release -Parallel 4 -SourcesOnly
```

Результат находится в `build/font-qt/qtbase-everywhere-src-6.8.3`.

## Условия распространения патчей

Файлы `*.patch` содержат изменения Qt Base 6.8.3 от 31 декабря 2026 года
и распространяются по GNU Lesser General Public License версии 3
(`LGPL-3.0-only`). Текст [LGPLv3](LGPL-3.0-only.txt) включает условия
[GPLv3](GPL-3.0-only.txt) с дополнительными разрешениями.
Изменения предоставляются без гарантий в пределах, допускаемых законом.

- Copyright (C) 2016, 2021, 2022 The Qt Company Ltd.
- Copyright (C) 2018 Intel Corporation.
- Изменения для NoteX — Copyright (C) 2026 alex4280.

Эти условия относятся к патчам Qt. Лицензия на код приложения NoteX
не предоставляется.
