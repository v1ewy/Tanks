# Tanks

Игра на C и OpenGL. Ветка `coursework/pl-optimization` содержит оптимизации отрисовки, поиска пути и подготовки матриц ботов, а также тестовый уровень для замеров.

Команды сборки выполняются из внутренней папки `Tanks`, рядом с `main.c` и `Assets`. Если репозиторий ещё не скачан, сначала клонируйте ветку и перейдите в корень репозитория.

```bash
git clone --branch coursework/pl-optimization https://github.com/v1ewy/Tanks.git
cd Tanks
```

## macOS

Нужны инструменты командной строки Xcode и Homebrew. Из корня репозитория:

```bash
brew install glfw
cd Tanks
glfw_prefix="$(brew --prefix glfw)"
clang -O2 -std=gnu17 -DGL_SILENCE_DEPRECATION -isystem Libs/include *.c \
    "$glfw_prefix/lib/libglfw.3.dylib" \
    -framework OpenGL -framework Cocoa -framework IOKit -framework CoreVideo \
    -framework AudioToolbox -framework CoreAudio -o tanks-macos.out
```

Из той же папки:

```bash
./tanks-macos.out                              # обычная игра
./tanks-macos.out --benchmark                  # автоматический выбор режима
./tanks-macos.out --benchmark --matrix=scalar  # скалярная подготовка матриц
```

На Apple Silicon автоматический режим выбирает скалярный код. Явный запрос `--matrix=avx2` на неподдерживаемой архитектуре завершится с сообщением об ошибке.

## Windows x64

Откройте **MSYS2 UCRT64**. Если для клонирования нужен Git, его можно установить командой `pacman -S --needed git`. Команды ниже начинаются в корне репозитория.

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-glfw
cd Tanks

build_tanks() {
    gcc -O2 -std=gnu17 "-march=$1" -I Libs/include *.c \
        /ucrt64/lib/libglfw3.a -lgdi32 -lopengl32 -lwinmm -lole32 -luuid \
        -o "$2"
}

build_tanks x86-64 Tanks.exe
```

Из той же папки:

```bash
./Tanks.exe                              # обычная игра
./Tanks.exe --benchmark                  # автоматически, как --matrix=auto
./Tanks.exe --benchmark --matrix=scalar  # скалярная подготовка матриц
./Tanks.exe --benchmark --matrix=avx2    # AVX2, если поддерживается процессором
```

### Сравнение scalar и AVX2

Используйте один `Tanks.exe`, собранный с `-march=x86-64`. Бенчмарк выполняет три секунды прогрева и пятнадцать секунд замера с отключённым VSync. Для сравнения оставьте одинаковые настройки и дождитесь завершения каждого прогона.

```bash
(
set -eo pipefail
mkdir -p ../win-benchmark
run=1
for mode in scalar avx2 avx2 scalar scalar avx2; do
    log="../win-benchmark/$run-$mode.txt"
    ./Tanks.exe --benchmark "--matrix=$mode" 2>&1 | tee "$log"
    grep -q '^Matrix workload:' "$log"
    run=$((run + 1))
    sleep 1
done
)
```

В логах `Matrix backend` показывает выбранный режим. `Matrix Prep` — время подготовки в наносекундах на бота, а `Matrix workload` — общее число подготовленных матриц и число матриц, обработанных AVX2. Для каждой версии сравнивайте медианы времени подготовки и FPS по трём прогонам.

### Сравнение флагов `-march`

Для отдельного сравнения настроек компилятора соберите `native` из того же коммита функцией `build_tanks`, определённой выше. В обоих запусках явно выбран скалярный режим подготовки матриц.

```bash
build_tanks native Tanks-native.exe
./Tanks.exe --benchmark --matrix=scalar
./Tanks-native.exe --benchmark --matrix=scalar
```

[Отчёт по оптимизациям](docs/tanks-optimization-report.docx)
