<div align="center">

<img src="src/assets/logo.png" alt="Логотип SOTF Visual" width="140" />

# SOTF Visual

**Внутриигровое меню производительности и визуалов для Sons Of The Forest — пресеты FPS, 2-минутный автотест, очистка сцены, метки и дополнения в чётком стеклянном окне.**

[![English](https://img.shields.io/badge/lang-English-1E1F26?style=flat-square)](README.md)
[![Українська](https://img.shields.io/badge/lang-%D0%A3%D0%BA%D1%80%D0%B0%D1%97%D0%BD%D1%81%D1%8C%D0%BA%D0%B0-1E1F26?style=flat-square)](README.uk.md)
[![Русский](https://img.shields.io/badge/lang-%D0%A0%D1%83%D1%81%D1%81%D0%BA%D0%B8%D0%B9-FF387C?style=flat-square)](README.ru.md)

<p>
  <a href="https://github.com/MultiVisual/sotf-visual/releases/latest"><img src="https://img.shields.io/github/v/release/MultiVisual/sotf-visual?style=for-the-badge&color=FF387C&label=%D0%A0%D0%95%D0%9B%D0%98%D0%97" alt="Последний релиз" /></a>
  <a href="https://github.com/MultiVisual/sotf-visual/releases"><img src="https://img.shields.io/github/downloads/MultiVisual/sotf-visual/total?style=for-the-badge&color=FFB03A&label=%D0%A1%D0%9A%D0%90%D0%A7%D0%98%D0%92%D0%90%D0%9D%D0%98%D0%99" alt="Скачивания" /></a>
  <img src="https://img.shields.io/badge/%D0%9B%D0%B8%D1%86%D0%B5%D0%BD%D0%B7%D0%B8%D1%8F-All_Rights_Reserved-1E1F26?style=for-the-badge" alt="Лицензия" />
  <img src="https://img.shields.io/badge/%D0%9F%D0%BB%D0%B0%D1%82%D1%84%D0%BE%D1%80%D0%BC%D0%B0-Windows_10%2F11_(x64)-0078D6?style=for-the-badge&logo=windows&logoColor=white" alt="Windows" />
  <img src="https://img.shields.io/badge/%D0%A1%D1%82%D0%B5%D0%BA-C%2B%2B17_%7C_D3D11_%7C_IL2CPP-00599C?style=for-the-badge&logo=cplusplus&logoColor=white" alt="Стек" />
  <a href="https://discord.gg/PhByFpv6pc"><img src="https://img.shields.io/badge/Discord-%D0%A1%D0%BE%D0%BE%D0%B1%D1%89%D0%B5%D1%81%D1%82%D0%B2%D0%BE-5865F2?style=for-the-badge&logo=discord&logoColor=white" alt="Discord" /></a>
</p>

**[Скачать](#download)** • **[Скриншоты](#showcase)** • **[Возможности](#features)** • **[Быстрый старт](#quick-start)** • **[Сборка](#build)** • **[Архитектура](#architecture)** • **[Сообщество](#community)**

</div>

---

<a id="download"></a>
## ⬇️ Скачать

<div align="center">

<a href="https://github.com/MultiVisual/sotf-visual/releases/latest">
  <img src="https://img.shields.io/badge/%D0%A1%D0%BA%D0%B0%D1%87%D0%B0%D1%82%D1%8C_%D0%BF%D0%BE%D1%81%D0%BB%D0%B5%D0%B4%D0%BD%D0%B8%D0%B9_%D1%80%D0%B5%D0%BB%D0%B8%D0%B7-SotfVisual.exe_(v3.3)-FF387C?style=for-the-badge&logo=github&logoColor=white" alt="Скачать последний релиз" />
</a>

</div>

<br />

| Файл | Платформа | Размер | Требования |
| :--- | :--- | :--- | :--- |
| **`SotfVisual.exe`** (DLL мода внутри) | Windows 10 / 11 (x64) | ~1.84 MB | Sons Of The Forest (Steam, Unity 2022.2.16f1, Direct3D 11) |

> [!NOTE]
> Файлы игры **не изменяются**. Все исходные значения графики запоминаются и полностью восстанавливаются при отключении (**Вычистить**). Если игра вылетит при применении настроек, следующий запуск пройдёт с оригинальной графикой.

> [!IMPORTANT]
> Версия **3.3** проверена на тестовом стенде и на `GameAssembly.dll` игры — отчёты из долгих кооп-сессий приветствуются в Issues. Поскольку программа загружает неподписанную DLL в другой процесс, возможны предупреждения Windows/антивируса.

---

<a id="showcase"></a>
## 🖼️ Демонстрация

<div align="center">
  <img src="docs/modes.png" alt="Вкладка режимов SOTF Visual" width="820" />
  <p><em>Вкладка режимов и пресетов FPS в программном стеклянном окне (остаётся чётким даже в режиме Potato)</em></p>
</div>

| Отключение деталей | Метки | Стиль меню |
| :---: | :---: | :---: |
| <img src="docs/remove.png" width="280" alt="Вкладка удаления" /> | <img src="docs/markers.png" width="280" alt="Вкладка меток" /> | <img src="docs/style.png" width="280" alt="Вкладка стиля" /> |

<div align="center">
  <img src="docs/launcher.png" alt="Лаунчер SOTF Visual" width="380" />
  <p><em>Лаунчер с подключением в один клик</em></p>
</div>

---

<a id="features"></a>
## ✨ Ключевые возможности

- **🚀 Пресеты Performance / Potato** — **Performance** сохраняет чёткую картинку, а **Potato** выжимает максимум FPS. Меню рисуется отдельным программным окном, поэтому текст остаётся идеально резким при любом масштабе рендера.
- **🧪 2-минутный автотест** — Встаньте там, где лагает, и `tune.cpp` замерит каждый переключатель, оставив только те, что реально добавляют FPS на вашем ПК.
- **🌿 Гибкая очистка мира** — Листва деревьев, кусты, трава, капли дождя, тени, облака, экранные эффекты, размытие в движении, масштаб рендера, дистанция LOD и лимит текстур.
- **📍 Локальные метки** — Враги, животные, полезный лут, входы в пещеры и друзья (видны только вам).
- **🔭 Дополнения на экране** — Прицел, компас с днём и временем, ночное видение, насыщенность цветов, зум по удержанию (`Alt`) и читаемая копия блокнота Кельвина.
- **💾 Именованные конфиги и откат** — Сохраняйте наборы настроек, делитесь ими с друзьями и полностью возвращайте графику кнопкой **Вычистить** без перезапуска игры.

> [!TIP]
> Интерфейс меню и лаунчера — на **русском языке**.

---

<a id="quick-start"></a>
## 🚀 Быстрый старт

1. Скачайте **`SotfVisual.exe`** со страницы [Releases](https://github.com/MultiVisual/sotf-visual/releases/latest). Больше ничего не нужно.
2. Запустите Sons Of The Forest и загрузитесь в мир.
3. Откройте **`SotfVisual.exe`** и нажмите **Подключить к игре**.
4. В игре коротко нажмите **правый Shift**, чтобы открыть меню.

Чтобы полностью убрать мод, нажмите **Вычистить** в меню или кнопку очистки в лаунчере.

В лаунчере также есть кнопки **Discord** и **GitHub**. Первое успешное подключение на компьютере один раз открывает [Discord-сервер](https://discord.com/invite/PhByFpv6pc) и [профиль GitHub](https://github.com/MultiVisual).

| Клавиша | Действие |
| :--- | :--- |
| **Правый Shift** | Открыть / закрыть меню |
| **`Alt`** (удержание) | Приближение (зум) |
| **Вычистить** | Вернуть все настройки игры и выгрузить модуль |

<details>
<summary><b>📁 Настройки, конфиги, логи и запуск от администратора</b></summary>

- Если игра запущена от имени **администратора**, запустите `SotfVisual.exe` так же.
- Все настройки, конфиги и лог хранятся в `%AppData%\MultiVisuals\SotfVisual` (`SotfVisual.log`).
- Старые настройки переносятся автоматически при первом запуске.

</details>

---

<a id="build"></a>
## 🛠️ Сборка из исходников

Нужен **Visual Studio 2026** (Community или Build Tools) с компонентом разработки на **C++**.

```bat
:: Собрать src\out\SotfVisual.exe (DLL мода встроена в него)
src\build.bat

:: Собрать вместе с тестовым инструментом
src\build.bat test

:: Проверить символы игры в вашей копии Sons Of The Forest
src\out\test.exe engine "C:\path\to\Sons Of The Forest"
```

---

<a id="architecture"></a>
## 🧠 Архитектура

Лаунчер ставит стандартный хук сообщений Windows на главный поток игры, и система загружает DLL мода, которую `SotfVisual.exe` несёт внутри и распаковывает в `%AppData%\MultiVisuals\SotfVisual`. Настройки графики читаются и меняются через публичный **IL2CPP API** (`engine.cpp`) с сохранением всех исходных значений. Метки и HUD рисуются в кадре **Direct3D 11** (`overlay.cpp`, `overlay.hlsl`), а меню работает в отдельном программном окне (`menu.cpp`, `canvas.h`).

<details>
<summary><b>📂 Структура кода (<code>src/</code>)</b></summary>

| Файл | Назначение |
| :--- | :--- |
| `engine.cpp`, `il2cpp.h` | Чтение/запись настроек через IL2CPP и безопасный откат |
| `visuals.cpp` | Метки, ночное видение, насыщенность, зум, блокнот Кельвина |
| `overlay.cpp`, `overlay.hlsl` | Рисование поверх кадра на Direct3D 11 и шейдеры |
| `menu.cpp`, `canvas.h`, `measure.h`, `theme.h` | Программное окно меню Liquid Glass |
| `configs.cpp` | Именованные INI-конфиги и защита от сбоев |
| `tune.cpp`, `boost.cpp` | 2-минутный автотест FPS и приоритет процесса |
| `launcher.cpp`, `main.cpp` | Лаунчер `SotfVisual.exe` и жизненный цикл DLL |

</details>

---

<a id="community"></a>
## 🌐 Полезные ссылки

<div align="center">

[![Discord](https://img.shields.io/badge/Discord-Multi_Visual-5865F2?style=for-the-badge&logo=discord&logoColor=white)](https://discord.gg/PhByFpv6pc)
[![Профиль MultiVisual](https://img.shields.io/badge/MultiVisual-%D0%9F%D1%80%D0%BE%D1%84%D0%B8%D0%BB%D1%8C_GitHub-181717?style=for-the-badge&logo=github)](https://github.com/MultiVisual)
[![Changelog](https://img.shields.io/badge/Changelog-%D0%98%D1%81%D1%82%D0%BE%D1%80%D0%B8%D1%8F_%D0%B8%D0%B7%D0%BC%D0%B5%D0%BD%D0%B5%D0%BD%D0%B8%D0%B9-FFB03A?style=for-the-badge&logo=readthedocs&logoColor=111216)](CHANGELOG.md)
[![Сообщить о баге](https://img.shields.io/badge/Issues-%D0%A1%D0%BE%D0%BE%D0%B1%D1%89%D0%B8%D1%82%D1%8C_%D0%BE_%D0%B1%D0%B0%D0%B3%D0%B5-E60039?style=for-the-badge&logo=github)](https://github.com/MultiVisual/sotf-visual/issues/new)
[![Third-Party](https://img.shields.io/badge/Credits-Third--Party-1E1F26?style=for-the-badge)](THIRD-PARTY.md)

</div>

---

<div align="center">
  <sub>Неофициальный фанатский проект — не связан с Endnight Games или Newnight. Иконки: <a href="THIRD-PARTY.md">Font Awesome Free</a> (SIL OFL 1.1).</sub>
</div>
