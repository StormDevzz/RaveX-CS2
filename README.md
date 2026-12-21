# RaveX_CS2

Открытый учебный проект оверлея для CS2 на C++20 под Visual Studio 2022 (x64, DLL) с меню на DirectX 11 и Dear ImGui.

> **Важно (отказ от ответственности):**
> Этот проект сделан исключительно в учебных целях (изучение C++, DirectX 11, ImGui и устройства памяти). Если ты решишь собрать или запустить его в игре, ты делаешь это полностью на свой страх и риск. Автор не несет никакой ответственности за твой аккаунт, возможную блокировку (VAC или любой другой бан) и любые другие последствия. Лучше запускай и тестируй все только в локальной тренировке с ботами и с параметром `-insecure`.

## Структура проекта

```text
RaveX_CS2/
├── main.cpp                  # Точка входа DLL и цикл оверлея
├── RaveX.vcxproj             # Файл проекта Visual Studio 2022
├── RaveX.sln                 # Решение Visual Studio
├── README.md                 # Этот файл
│
├── combat/                   # Модули категории Combat
│   ├── aimbot.hpp / .cpp     # Aimbot (наведение, FOV, плавность, проверка видимости)
│   ├── triggerbot.hpp / .cpp # TriggerBot (авто-выстрел по прицелу)
│   └── autoknife.hpp / .cpp  # AutoKnife (переключение на нож вблизи)
│
├── movement/                 # Модули категории Movement
│   ├── movement.hpp          # Объявления BHop и Strafe
│   ├── bhop.cpp              # BHop
│   └── strafe.cpp            # Air Strafe
│
├── render/                   # Визуальные модули и рендер
│   ├── visuals.hpp / .cpp    # ESP, Chams, Tracers, Shot Line
│   ├── overlay.hpp / .cpp    # Окно оверлея и DirectX 11
│   ├── norender.hpp / .cpp   # No Flash, No Smoke, No Sky, No Fog, No Shadows и др.
│   ├── handfov.hpp / .cpp    # HandFov (настройка положения и FOV рук)
│   └── freelook.hpp / .cpp   # FreeLook (вид от третьего лица)
│
├── hud/                      # Элементы HUD
│   └── hud.hpp / .cpp        # FPS Counter, Session Timer, HitMark, Watermark
│
├── misc/                     # Разное
│   └── misc.hpp / .cpp       # AutoTwerk и утилиты
│
├── ui/                       # Интерфейс меню
│   ├── gui.hpp               # Заголовок меню
│   ├── gui_simple.cpp        # Окно ImGui, вкладки, бинды, темы и анимации
│   └── fonts.hpp             # Встроенные шрифты и иконки
│
├── core/                     # Ядро и вспомогательные модули
│   ├── cheat.hpp / .cpp      # Основной цикл обработки сущностей и модулей
│   ├── offsets.hpp / .cpp    # Загрузка оффсетов и кэш ConVar
│   ├── config.hpp / .cpp     # Сохранение и загрузка конфигов в JSON
│   ├── datatypes.hpp / .cpp  # Векторы, матрицы и структуры
│   ├── math_utils.hpp / math.cpp
│   ├── memory_utils.hpp / .cpp
│   ├── log.hpp / .cpp        # Логирование в файл
│   ├── paths.hpp             # Пути к конфигам, логам и оффсетам
│   └── signature_scanner.hpp / .cpp
│
├── imgui/                    # Dear ImGui
├── offsets/                  # Готовые JSON-дампы оффсетов
│   ├── offsetsDump.json
│   └── clientDump.json
└── third_party/
    └── json.hpp              # nlohmann/json
```

## Что есть внутри

### Combat
- **Aimbot** - выбор кости (голова, шея, грудь, умный режим), радиус FOV, плавность, мертвая зона, максимальная дистанция, динамический FOV, проверка видимости и фиксация цели.
- **TriggerBot** - выстрел при наведении прицела на противника, настройка задержки и проверка видимости.
- **AntiAim** - настройка скорости вращения (Yaw) и смещения наклона (Pitch).
- **AutoKnife** - автоматическое переключение на нож, когда противник рядом.

### Render
- **Chams** - 4 стиля отрисовки (Неон, Стекло, Сетка, Плоский), раздельные цвета для видимых целей и целей за стеной, подсветка оружия и бомбы.
- **HandFov** - настройка FOV и смещения рук (X / Y / Z).
- **FreeLook** - камера от третьего лица с настройкой дистанции и углов (в тренировке с ботами нужен `sv_cheats 1`).
- **ESP** - 2D/3D-боксы, заливка, скругление, скелет, полоса здоровья, ник, направление взгляда и фильтр команд.
- **Tracers** - линии от прицела к голове цели.
- **Shot Line** - траектория выстрела с отметкой попадания.
- **NoRender (`render/norender.cpp`)** - No Flash, No Smoke, No Sky, No Fog, No Shadows, Low Poly Models, Disable Post Processing, No Ragdolls.
- **HitMark** - анимированный маркер попадания в центре экрана.

### Movement
- **BHop** - автоматический прыжок при касании земли.
- **Strafe** - авто-стрейф A/D в воздухе по движению мыши.

### HUD
- **FPS Counter** - счетчик FPS в левом верхнем углу.
- **Session Timer** - таймер текущей сессии в правом верхнем углу.
- **Watermark** - водяной знак RaveX.

### Misc и Config
- **AutoTwerk** - авто-присед с автоопределением твоей клавиши приседа.
- Смена клавиши открытия меню (по умолчанию `Insert`), переключение светлой/темной темы и звук переключения модулей.
- Сохранение и загрузка конфигов в JSON, 5 быстрых слотов и автосохранение.

## Как собрать

1. Установи Visual Studio 2022 с компонентами для разработки на C++ под Windows.
2. Открой `RaveX.sln` в Visual Studio.
3. Выбери конфигурацию **Release** и платформу **x64**.
4. Собери решение (`Build -> Build Solution`) или запусти через консоль:
   ```powershell
   MSBuild RaveX.sln /p:Configuration=Release /p:Platform=x64
   ```
5. Готовая библиотека появится по пути `x64\Release\RaveX.dll`.

## Оффсеты

Готовые файлы оффсетов уже лежат в репозитории в папке `offsets/`:
- `offsets/offsetsDump.json` - базовые оффсеты (`viewMatrix`, `entityList` и т.д.).
- `offsets/clientDump.json` - оффсеты полей клиента (`m_iHealth`, `m_iTeamNum` и т.д.).

Перед запуском скопируй оба файла (`offsetsDump.json` и `clientDump.json`) в папку:
`%LOCALAPPDATA%\RaveX\Data\Offsets\`

Полный путь на Windows выглядит так:
`C:\Users\<ТвойПользователь>\AppData\Local\RaveX\Data\Offsets\`

Если папка еще не создана, просто создай ее вручную (или она появится после первого запуска).

## Как запустить (инжект DLL)

Проект собирается в обычную 64-битную DLL (`x64\Release\RaveX.dll`), поэтому для запуска в локальной тренировке понадобится любой x64 DLL-инжектор, например [Extreme Injector](https://github.com/master131/ExtremeInjector).

1. Скопируй `offsetsDump.json` и `clientDump.json` из папки `offsets/` проекта в `%LOCALAPPDATA%\RaveX\Data\Offsets\`.
2. Запусти CS2 в локальном тестовом режиме с параметром запуска `-insecure` (тренировка с ботами).
3. Открой [Extreme Injector](https://github.com/master131/ExtremeInjector), выбери процесс `cs2.exe`, добавь собранный файл `x64\Release\RaveX.dll` и нажми `Inject`.
4. В игре нажми `Insert`, чтобы открыть или скрыть меню.

> **Антивирус и инжект:**
> Windows Defender и другие антивирусы часто ругаются на DLL-инжекторы (или удаляют их), потому что инжект работает с памятью другого процесса. На время инжекта лучше временно отключить **"Защита в режиме реального времени"** в Безопасности Windows (или добавить папку с инжектором и `RaveX.dll` в исключения). При этом **"Облачная защита"** и **"Автоматическая отправка образцов"** можно оставить включенными - они не мешают. Если будешь скачивать Extreme Injector, бери его только с официального GitHub-репозитория по ссылке выше, а после тестов не забудь вернуть защиту обратно.
>
> ![Настройки Безопасности Windows](assets/defender.png)
>
> Пример того, как Windows Defender может сразу поместить `Extreme Injector v3.exe` в карантин еще при попытке запуска:
>
> ![Предупреждение Windows Defender на Extreme Injector](assets/defender_warning.png)

## Требования

- Windows 10 / 11 (x64)
- Visual Studio 2022 (MSVC C++20)
- Установленная CS2 в Steam
