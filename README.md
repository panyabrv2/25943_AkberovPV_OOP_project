# Акберов Павел Вейсал оглы 25943
# TournamentDesk

TournamentDesk — программа для проведения круговых турниров. Она составляет расписание, сохраняет результаты матчей и пересчитывает турнирную таблицу.

## Как запустить на Windows

### 1. Скачать проект

На странице репозитория выберите **Code → Download ZIP** и распакуйте архив.

### 2. Установить программы для сборки

- **Visual Studio Community 2022** с компонентом **Разработка классических приложений на C++** (Desktop development with C++). [Скачать Visual Studio 2022](https://learn.microsoft.com/en-us/visualstudio/releases/2022/release-history)
- **CMake 3.22 или новее.** Выберите установщик Windows x64 и включите добавление CMake в `PATH`. [Скачать CMake](https://cmake.org/download/)
- **Qt 6.5 или новее.** В Qt Online Installer выберите **Custom installation**, затем отметьте комплект **MSVC 2022 64-bit** у нужной версии Qt. [Скачать Qt](https://www.qt.io/development/download-qt-installer-oss)

При первой сборке CMake скачает SQLite. Для этого понадобится интернет.

### 3. Собрать и запустить

Откройте PowerShell в папке с `CMakeLists.txt` и выполните команды по очереди. В первой команде укажите путь к папке `msvc2022_64` внутри установленной версии Qt.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 "-DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64" -DBUILD_TESTING=OFF
cmake --build build --config Release --target tournament
.\build\app\Release\tournament.exe
```

После сборки `build\app\Release\tournament.exe` можно открывать из Проводника.

## Что попробовать

Кнопка **Демо-турнир** открывает готовое расписание и таблицу. Во втором туре можно изменить счёт матча **Волна — Север** с **1:3** на **2:0**. После сохранения «Волна» выйдет на первое место.

Чтобы создать свой турнир, добавьте хотя бы две команды на вкладке **Участники** и нажмите **Составить расписание**. Рабочий и демонстрационный турниры сохраняются в отдельных файлах в `%LOCALAPPDATA%\TournamentDesk`.

## Как передать готовую программу

Скопируйте или заархивируйте всю папку `build\app\Release`. В ней находятся `tournament.exe`, библиотеки и папка `platforms`. На другом компьютере распакуйте папку, установите [Microsoft Visual C++ Redistributable x64](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist/) и откройте `tournament.exe`.

## Исходный код

[Модель турнира](source/tournament.cpp), [интерфейс](source/window.cpp), [хранилище SQLite](source/storage.cpp) и [UML-диаграмма](tournament-uml.mmd).
