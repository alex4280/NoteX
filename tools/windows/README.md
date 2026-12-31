# Сборка и тестирование NoteX в Windows

[Установка инструментов и первая сборка](../../README.md#сборка)

Команды ниже выполняются из корня проекта в PowerShell 7. Перед повторной
сборкой закройте NoteX, запущенный из соответствующей папки, сохранив документы.
В новом сеансе терминала снова укажите путь к Qt.

```powershell
$env:CMAKE_PREFIX_PATH = (Resolve-Path .\build\font-qt\sdk).Path
```

## Подготовка Qt

Для полной проверки проекта используйте [Qt с патчами NoteX](qt/README.md).
В стандартном Qt 6.8.3 после правки до завершения разметки последняя строка
может оказаться недоступной, а при отключении разметки продолжают работать
её таймеры. За эти случаи отвечают проверки `immediateEditKeepsLastLineReachable`
и `disablingLayoutPausesPendingBlocks`.

Команда из шага 3 основной инструкции готовит Qt для Release. Для Debug
выполните её ещё раз с параметром `-Configuration Debug`. Оба варианта
устанавливаются в `build/font-qt/sdk`. При первой сборке NoteX с другим
комплектом Qt добавьте `-Fresh`.

## Сборка с тестами

```powershell
pwsh -NoProfile -File .\tools\windows\build.ps1 -Configuration Release -Test
```

Скрипт находит инструменты MSVC через `vswhere`, подготавливает окружение x64,
вызывает CMake с генератором Ninja Multi-Config и запускает CTest. Для нестандартной
установки MSVC в переменной окружения `NOTEX_MSVC_SETUP` можно задать путь
к `vcvars64.bat`. Для отладочной сборки замените `Release` на `Debug`.

| Параметр | Действие |
| --- | --- |
| `-ConfigureOnly` | Настроить проект без компиляции |
| `-Parallel 2` | Ограничить число одновременных заданий двумя |
| `-Fresh` | Пересоздать кэш CMake, например после смены Qt |
| `-CleanFirst` | Очистить результаты выбранной конфигурации перед сборкой |
| `-Test` | Включить сборку тестов и запустить их |

Файлы программы находятся в `build/windows-msvc/Release`, тестовые программы —
в `build/windows-msvc/tests/Release`. По умолчанию тестовые цели собираются
и без параметра `-Test`.

## Повторная проверка

В уже собранном проекте можно посмотреть список тестов, проверить только
файловые операции или выполнить весь набор.

```powershell
ctest --preset windows-release -N
ctest --preset windows-release -R '^notex_core_tests$'
ctest --preset windows-release --output-on-failure
```

Для проверок интерфейса нужен активный графический сеанс с доступными шрифтами
Segoe UI Variable, Golos Text и Inter. Два последних входят в проект.
Во время прогона оставьте фокус тестовому окну и не перемещайте указатель мыши.
Проверки, требующие дополнительной поддержки со стороны Qt или наличия принтера,
могут быть пропущены. Подробный журнал CTest находится в
`build/windows-msvc/Testing/Temporary/LastTest.log`.

## Сборка только приложения

Если сборка тестов не требуется, откройте **Developer PowerShell for VS 2022**
с окружением MSVC x64. Проверьте путь к Qt в `CMAKE_PREFIX_PATH` и выполните
следующие команды.

```powershell
cmake --preset windows-msvc -DBUILD_TESTING=OFF
cmake --build --preset windows-release --target notex_runtime
```

При следующей настройке без флага `-DBUILD_TESTING=OFF` общий профиль снова
включит тесты.
