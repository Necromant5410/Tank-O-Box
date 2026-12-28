# Tank-o-Box Solo 0.3

Неофициальная адаптация для одиночной игры на Apple Silicon с macOS 15 и новее.
Нативное приложение использует AppKit, Core Graphics и собственный программный
3D-рендерер на C. Боевая логика написана заново. В кампании 55 карт, но часть
заданий упрощена. Оригинальные игровые данные в репозиторий не входят.

## Сборка на Mac

Нужны инструменты Apple Command Line Tools, Python 3.10 или новее, шрифт Arial Bold
и libarchive с поддержкой RAR. Для установки инструментов Apple выполните
`xcode-select --install`, если они ещё не установлены.

Поддерживается ZIP версии 2.0 с файлами `Tank-o-Box/data_00.rar` и
`Tank-o-Box/game_icon.ico`. Укажите путь к своей копии. ISO и Windows-установщик
этому импортёру не подходят. Скрипт проверяет версию по SHA-256 архива данных.

```bash
cd native
python3 -m venv .venv
source .venv/bin/activate
python3 -m pip install -r requirements.txt
python3 import_game.py "$HOME/Downloads/Tank-o-Box.zip"
bash Build.command
```

Если системная libarchive не читает RAR, можно установить `brew install libarchive`
и перед импортом выполнить
`export LIBARCHIVE="$(brew --prefix libarchive)/lib/libarchive.dylib"`.

Скрипт создаёт приложение в новой папке `native/Local.*`, подписывает его локально
и открывает. После сборки для игры нужен только файл приложения. Настройки и
прогресс хранятся через NSUserDefaults в домене `local.tankobox.solo`.

## Управление

Пробел начинает миссию и управляет огнём. WASD или стрелки двигают танк.
V переключает камеру между слежением и обзором поля. P ставит игру на паузу,
M переключает звук, R перезапускает миссию. Tab открывает выбор миссии,
Esc закрывает игру. Подробнее в [инструкции](native/README.txt).

## Проверка

После импорта выполните в каталоге `native` на macOS или Linux с GCC/Clang:

```bash
cc -std=c11 -O2 -Wall -Wextra test.c art.S -lm -o /tmp/tank-solo-test
/tmp/tank-solo-test
```

Для импорта в Linux нужен шрифт DejaVu Sans Bold. Тест проверяет точки старта
и очереди появления техники на всех картах, переходы между миссиями и отдельные
боевые ситуации. Для проверки волн тест убирает противников программно.
Графическое окно, звук и сохранение настроек требуют отдельной проверки на Mac.
