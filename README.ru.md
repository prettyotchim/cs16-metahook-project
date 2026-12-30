<div align="center">

# Counter-Strike 1.6 — Мод MetaHook

**Современная графика, скины, умные боты, игровые режимы и 36 карт для Steam Counter-Strike 1.6.**

[English](README.md) · **Русский**

[![Скачать последний релиз](https://img.shields.io/badge/СКАЧАТЬ-Полный_мод_(v1.1.0)-2ea44f?style=for-the-badge&logo=github)](https://github.com/prettyotchim/cs16-metahook-project/releases/latest)

**Windows 10/11 и Linux (Steam Proton)** · Бесплатно · Требуется Steam CS 1.6

</div>

---

## Скачивание и установка (Windows — 3 шага)

> **Перед началом:** у вас должна быть установлена **Counter-Strike 1.6 в Steam** *(обычная версия — **не** переключайте на `steam_legacy`)*. Запустите игру хотя бы один раз через Steam.

1. **[Откройте последний релиз](https://github.com/prettyotchim/cs16-metahook-project/releases/latest)** и скачайте файл **`CS16-MetaHook-Full-v1.1.0.zip`** *(не скачивайте автоматические файлы «Source code» внизу)*.
2. **Распакуйте** архив в любую папку (например, в «Загрузки» или на рабочий стол).
3. Дважды нажмите на **`install_windows.bat`**.
   - Установщик сам найдёт вашу папку Steam `Half-Life`, аккуратно скопирует файлы *(сохранив резервные копии заменяемых файлов Valve и ваши личные конфиги)* и автоматически создаст:
     - **Ярлык на рабочем столе:** **`CS 1.6 MetaHook`** *(соло с ботами)*
     - **Папку в меню «Пуск» (`CS 1.6 MetaHook`):** *Играть*, *Лаунчер и к другу*, *Удалить*
     - **Запись в Windows:** *Параметры → Приложения → Установленные приложения → **`CS 1.6 MetaHook Mod`***
   - После установки скачанную папку с архивом можно спокойно удалить!

В игре нажмите **`L`**, чтобы открыть главное меню. Язык меню (**русский / английский**) переключается прямо в шапке.

### Как удалить мод (Windows)

Удалить мод можно в любой момент **любым** удобным способом:
- **Пуск → Параметры → Приложения → Установленные приложения** → **`CS 1.6 MetaHook Mod`** → **Удалить**
- **Пуск → `CS 1.6 MetaHook` → `Удалить CS 1.6 MetaHook`**
- Или запустить `uninstall_windows.bat` в папке `Half-Life`

Деинсталлятор удалит все файлы мода, ярлыки и ссылки сервера, восстановит оригинальные файлы Steam из резервной копии *(не трогая `hl.exe`, `hw.dll`, `valve\` и `config.cfg`)* и спросит, оставить ли ваши личные настройки мода.

---

## Скриншоты (карты из сборки)

<table>
  <tr>
    <td align="center"><img src="cstrike/metahook/maps/de_lake_csgo.png" width="280" alt="de_lake_csgo"><br><sub>de_lake_csgo</sub></td>
    <td align="center"><img src="cstrike/metahook/maps/de_bank_csgo.png" width="280" alt="de_bank_csgo"><br><sub>de_bank_csgo</sub></td>
    <td align="center"><img src="cstrike/metahook/maps/css_dust2night_go.png" width="280" alt="css_dust2night_go"><br><sub>css_dust2night_go</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="cstrike/metahook/maps/valorant_pearl.png" width="280" alt="valorant_pearl"><br><sub>valorant_pearl</sub></td>
    <td align="center"><img src="cstrike/metahook/maps/valorant_sunset.png" width="280" alt="valorant_sunset"><br><sub>valorant_sunset</sub></td>
    <td align="center"><img src="cstrike/metahook/maps/cs_japansion.png" width="280" alt="cs_japansion"><br><sub>cs_japansion</sub></td>
  </tr>
</table>

---

## Что внутри

- **Единое меню (`L`)** — все настройки в одном окне, поиск, светлая/тёмная тема и переключение **RU / EN**.
- **Современная графика и погода** — ночь, закат, зима, дождь/снег, отражения, лужи, лучи света, неоновая сетка и размытие. Любой эффект можно отключить ради FPS.
- **Скины и ножи** — модели CS:GO / CS2 с 3D-превью, осмотром (`F`) и ротацией. Ванильные модели остаются доступны (`default`).
- **Новый HUD, радар и прицел** — обновлённый счёт, авто-радар, 3D-голограмма на оружии, кастомный прицел (follow recoil, RGB) и эффекты хедшота в стиле CS2.
- **Игровые режимы** — Deathmatch (CSDM), Retake, Escalation, Flying Scoutsman, Снежки, GunGame и Zeus x27 — плюс способности (Phase, Push, Teleport, Wall, Recall).
- **Умные боты (ИИ 1–100)** — боты YaPB с плавной сложностью от 1 до 100, анти-кемпом и отдельным локальным сервером без просадок FPS.
- **36 карт сразу в архиве** — 28 основных карт (CS:GO, Valorant, зимние и классика) + 3 арены Escalation + 4 карты Flying Scoutsman + `de_dust2_2x2_xmas`.
- **X-Ray для зрителей и демки** — 3D-рамки/скелет в режиме наблюдения и автозапись POV-демок с перемоткой и закладками.

---

## Управление

| Клавиша | Действие |
|---|---|
| `L` | Открыть / закрыть главное меню мода |
| `P` | Быстрый выбор карты и режима |
| `F` | Осмотр скина оружия |
| `X` | Включить / выключить Spectator X-Ray |
| `Q` / `Shift` / `V` / `Z` / `C` | Способности (Phase / Push / Teleport / Wall / Recall) |
| `E` / `H` | Вид от третьего лица / смена плеча |
| `F3` / `J` | Панель управления демкой / скрыть интерфейс демки |

*Любую клавишу можно переназначить внутри меню `L`.*

---

## Частые вопросы

<details>
<summary><b>Windows Defender / SmartScreen показывает предупреждение</b></summary>

Это любительский мод с неподписанными `.dll` плагинами (самоподписанные сертификаты не используются, потому что Windows 11 Smart App Control их блокирует). Нажмите **Подробнее → Выполнить в любом случае** на `install_windows.bat` или `run_game.vbs`. Установщик автоматически снимает блокировку со всех скачанных файлов. Запускайте игру через **`run_game.vbs`** (или ярлык на рабочем столе) либо **`start_game.bat`**, но не `cs16_launcher.exe`.
</details>

<details>
<summary><b>Низкий FPS или не нужны шейдеры</b></summary>

Нажмите **`L`**, откройте вкладку **Мир** и выключите тяжёлые эффекты (*Motion Blur*, *GTAO*, *Bloom*, *Лучи света*, *Погода*) — или выключите **Master Switch** для классического FPS.
</details>

<details>
<summary><b>Игра не запускается или вылетает при старте</b></summary>

Убедитесь, что Steam CS 1.6 стоит на **основной ветке** (НЕ `steam_legacy`): в Steam ПКМ по Counter-Strike → *Свойства → Бета-версии → Нет*. После этого нажмите **Проверить целостность файлов игры** и снова запустите `install_windows.bat`.
</details>

<details>
<summary><b>Установка на Linux / Steam Proton</b></summary>

1. Скачайте **`CS16-MetaHook-Full-v1.1.0.zip`** из [Релизов](https://github.com/prettyotchim/cs16-metahook-project/releases/latest) и распакуйте прямо в `Half-Life/` (`~/.local/share/Steam/steamapps/common/Half-Life/`).
2. Выполните:
   ```bash
   chmod +x setup_proton.sh launch_proton.sh cs_menu.sh
   ./setup_proton.sh
   ```
3. В Steam → Counter-Strike → *Свойства*:
   - **Совместимость:** принудительно **Proton Experimental** (или Proton 9.x).
   - **Параметры запуска:** `"/полный/путь/к/Half-Life/launch_proton.sh" %command%`
4. Запускайте игру как обычно через Steam.
</details>

---

## Дополнительная документация

- **Выделенный сервер на Linux (Docker):** [server_docker/README_SERVER.ru.md](server_docker/README_SERVER.ru.md)
- **Инструкция для AI-агента (EN):** [docs/AI_AGENT.md](docs/AI_AGENT.md)
- **Сборка плагинов из исходников (EN):** [BUILD.md](BUILD.md)
- **История обновлений (EN):** [docs/CHANGELOG.md](docs/CHANGELOG.md)

<div align="center">
<sub>Используются проекты сообщества: MetaHookSv, <a href="https://github.com/mikkokko/csldr">CSLDR</a>, ReHLDS, ReGameDLL, Metamod-R, AMX Mod X, YaPB и пользовательские карты/ассеты. Не связано с Valve.</sub>
</div>
