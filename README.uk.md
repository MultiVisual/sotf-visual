<div align="center">

<img src="src/assets/logo.png" alt="Логотип SOTF Visual" width="140" />

# SOTF Visual

**Внутрішньоігрове меню продуктивності та візуалів для Sons Of The Forest — пресети FPS, 2-хвилинний автотест, очищення сцени, мітки та корисні доповнення у чіткому скляному вікні.**

[![English](https://img.shields.io/badge/lang-English-1E1F26?style=flat-square)](README.md)
[![Українська](https://img.shields.io/badge/lang-%D0%A3%D0%BA%D1%80%D0%B0%D1%97%D0%BD%D1%81%D1%8C%D0%BA%D0%B0-FF387C?style=flat-square)](README.uk.md)
[![Русский](https://img.shields.io/badge/lang-%D0%A0%D1%83%D1%81%D1%81%D0%BA%D0%B8%D0%B9-1E1F26?style=flat-square)](README.ru.md)

<p>
  <a href="https://github.com/MultiVisual/sotf-visual/releases/latest"><img src="https://img.shields.io/github/v/release/MultiVisual/sotf-visual?style=for-the-badge&color=FF387C&label=%D0%A0%D0%95%D0%9B%D0%86%D0%97" alt="Останній реліз" /></a>
  <a href="https://github.com/MultiVisual/sotf-visual/releases"><img src="https://img.shields.io/github/downloads/MultiVisual/sotf-visual/total?style=for-the-badge&color=FFB03A&label=%D0%97%D0%90%D0%92%D0%90%D0%9D%D0%A2%D0%90%D0%96%D0%95%D0%9D%D0%AC" alt="Завантаження" /></a>
  <img src="https://img.shields.io/badge/%D0%9B%D1%96%D1%86%D0%B5%D0%BD%D0%B7%D1%96%D1%8F-All_Rights_Reserved-1E1F26?style=for-the-badge" alt="Ліцензія" />
  <img src="https://img.shields.io/badge/%D0%9F%D0%BB%D0%B0%D1%82%D1%84%D0%BE%D1%80%D0%BC%D0%B0-Windows_10%2F11_(x64)-0078D6?style=for-the-badge&logo=windows&logoColor=white" alt="Windows" />
  <img src="https://img.shields.io/badge/%D0%A1%D1%82%D0%B5%D0%BA-C%2B%2B17_%7C_D3D11_%7C_IL2CPP-00599C?style=for-the-badge&logo=cplusplus&logoColor=white" alt="Стек" />
  <a href="https://discord.gg/PhByFpv6pc"><img src="https://img.shields.io/badge/Discord-%D0%A1%D0%BF%D1%96%D0%BB%D1%8C%D0%BD%D0%BE%D1%82%D0%B0-5865F2?style=for-the-badge&logo=discord&logoColor=white" alt="Discord" /></a>
</p>

**[Завантажити](#download)** • **[Скріншоти](#showcase)** • **[Можливості](#features)** • **[Швидкий старт](#quick-start)** • **[Збірка](#build)** • **[Архітектура](#architecture)** • **[Спільнота](#community)**

</div>

---

<a id="download"></a>
## ⬇️ Завантаження

<div align="center">

<a href="https://github.com/MultiVisual/sotf-visual/releases/latest">
  <img src="https://img.shields.io/badge/%D0%97%D0%B0%D0%B2%D0%B0%D0%BD%D1%82%D0%B0%D0%B6%D0%B8%D1%82%D0%B8_%D0%BE%D1%81%D1%82%D0%B0%D0%BD%D0%BD%D1%96%D0%B9_%D1%80%D0%B5%D0%BB%D1%96%D0%B7-SotfVisual.exe_(v3.3)-FF387C?style=for-the-badge&logo=github&logoColor=white" alt="Завантажити останній реліз" />
</a>

</div>

<br />

| Файл | Платформа | Розмір | Вимоги |
| :--- | :--- | :--- | :--- |
| **`SotfVisual.exe`** (DLL мода всередині) | Windows 10 / 11 (x64) | ~1.84 MB | Sons Of The Forest (Steam, Unity 2022.2.16f1, Direct3D 11) |

> [!NOTE]
> Файли гри **не змінюються**. Усі початкові налаштування графіки зберігаються та повністю відновлюються при відключенні (**Вычистить**). Якщо гра впаде під час застосування налаштувань, наступний запуск відбудеться з оригінальною графікою.

> [!IMPORTANT]
> Версія **3.3** перевірена на тестовому стенді та на `GameAssembly.dll` гри — відгуки з довгих кооп-сесій вітаються в Issues. Оскільки програма завантажує непідписану DLL в інший процес, можливі попередження Windows/антивірусу.

---

<a id="showcase"></a>
## 🖼️ Демонстрація

<div align="center">
  <img src="docs/modes.png" alt="Вкладка режимів SOTF Visual" width="820" />
  <p><em>Вкладка режимів і пресетів FPS у програмному скляному вікні (залишається чітким навіть у режимі Potato)</em></p>
</div>

| Вимкнення деталей | Мітки | Стиль меню |
| :---: | :---: | :---: |
| <img src="docs/remove.png" width="280" alt="Вкладка видалення" /> | <img src="docs/markers.png" width="280" alt="Вкладка міток" /> | <img src="docs/style.png" width="280" alt="Вкладка стилю" /> |

<div align="center">
  <img src="docs/launcher.png" alt="Лаунчер SOTF Visual" width="380" />
  <p><em>Лаунчер з підключенням одним кліком</em></p>
</div>

---

<a id="features"></a>
## ✨ Ключові можливості

- **🚀 Пресети Performance / Potato** — **Performance** зберігає чіткість картинки, а **Potato** вичавлює максимум FPS. Меню малюється окремим програмним вікном, тому текст залишається ідеально різким на будь-якому масштабі рендеру.
- **🧪 2-хвилинний автотест** — Станьте у місці, де лагає, і `tune.cpp` самостійно виміряє кожен перемикач, залишивши лише ті, що реально додають FPS на вашому ПК.
- **🌿 Гнучке очищення світу** — Листя дерев, кущі, трава, краплі дощу, тіні, хмари, екранні ефекти, розмиття в русі, масштаб рендеру, дистанція LOD і ліміт текстур.
- **📍 Локальні мітки** — Вороги, тварини, корисний лут, входи до печер та друзі (видимі лише вам).
- **🔭 Доповнення на екрані** — Приціл, компас із днем і часом, нічне бачення, насиченість кольорів, зум на утримання (`Alt`) і чітка копія блокнота Кельвіна.
- **💾 Іменовані конфіги та відкат** — Зберігайте набори налаштувань, діліться ними з друзями та повністю повертайте графіку кнопкою **Вычистить** без перезапуску гри.

> [!TIP]
> Інтерфейс меню та лаунчера виконано **російською мовою**.

---

<a id="quick-start"></a>
## 🚀 Швидкий старт

1. Завантажте **`SotfVisual.exe`** зі сторінки [Releases](https://github.com/MultiVisual/sotf-visual/releases/latest). Більше нічого не потрібно.
2. Запустіть Sons Of The Forest і завантажтесь у світ.
3. Відкрийте **`SotfVisual.exe`** і натисніть **Подключить к игре**.
4. У грі коротко натисніть **правий Shift**, щоб відкрити меню.

Щоб повністю прибрати мод, натисніть **Вычистить** у меню або кнопку очищення в лаунчері.

У лаунчері також є кнопки **Discord** і **GitHub**. Перше успішне підключення на комп'ютері один раз відкриває [Discord-сервер](https://discord.com/invite/PhByFpv6pc) і [профіль GitHub](https://github.com/MultiVisual).

| Клавіша | Дія |
| :--- | :--- |
| **Правий Shift** | Відкрити / закрити меню |
| **`Alt`** (утримання) | Наближення (зум) |
| **Вычистить** | Повернути всі налаштування гри та вивантажити модуль |

<details>
<summary><b>📁 Налаштування, конфіги, логи та запуск від адміністратора</b></summary>

- Якщо гра запущена від імені **адміністратора**, запустіть `SotfVisual.exe` так само.
- Усі налаштування, конфіги й журнал зберігаються у `%AppData%\MultiVisuals\SotfVisual` (`SotfVisual.log`).
- Старі налаштування переносяться автоматично під час першого запуску.

</details>

---

<a id="build"></a>
## 🛠️ Збірка з вихідного коду

Потрібен **Visual Studio 2026** (Community або Build Tools) із компонентом розробки на **C++**.

```bat
:: Зібрати src\out\SotfVisual.exe (DLL мода вбудована в нього)
src\build.bat

:: Зібрати разом із тестовим інструментом
src\build.bat test

:: Перевірити символи гри у вашій копії Sons Of The Forest
src\out\test.exe engine "C:\path\to\Sons Of The Forest"
```

---

<a id="architecture"></a>
## 🧠 Архітектура

Лаунчер встановлює стандартний хук повідомлень Windows на головний потік гри, і система завантажує DLL мода, яку `SotfVisual.exe` несе всередині та розпаковує в `%AppData%\MultiVisuals\SotfVisual`. Налаштування графіки читаються та змінюються через публічний **IL2CPP API** (`engine.cpp`) зі збереженням усіх початкових значень. Мітки та HUD малюються у кадрі **Direct3D 11** (`overlay.cpp`, `overlay.hlsl`), а меню працює в окремому програмному вікні (`menu.cpp`, `canvas.h`).

<details>
<summary><b>📂 Структура коду (<code>src/</code>)</b></summary>

| Файл | Призначення |
| :--- | :--- |
| `engine.cpp`, `il2cpp.h` | Читання/запис налаштувань через IL2CPP і безпечний відкат |
| `visuals.cpp` | Мітки, нічне бачення, насиченість, зум, блокнот Кельвіна |
| `overlay.cpp`, `overlay.hlsl` | Малювання поверх кадру на Direct3D 11 і шейдери |
| `menu.cpp`, `canvas.h`, `measure.h`, `theme.h` | Програмне вікно меню Liquid Glass |
| `configs.cpp` | Іменовані INI-конфіги та захист від збоїв |
| `tune.cpp`, `boost.cpp` | 2-хвилинний автотест FPS та пріоритет процесу |
| `launcher.cpp`, `main.cpp` | Лаунчер `SotfVisual.exe` і життєвий цикл DLL |

</details>

---

<a id="community"></a>
## 🌐 Корисні посилання

<div align="center">

[![Discord](https://img.shields.io/badge/Discord-Multi_Visual-5865F2?style=for-the-badge&logo=discord&logoColor=white)](https://discord.gg/PhByFpv6pc)
[![Профіль MultiVisual](https://img.shields.io/badge/MultiVisual-%D0%9F%D1%80%D0%BE%D1%84%D1%96%D0%BB%D1%8C_GitHub-181717?style=for-the-badge&logo=github)](https://github.com/MultiVisual)
[![Changelog](https://img.shields.io/badge/Changelog-%D0%86%D1%81%D1%82%D0%BE%D1%80%D1%96%D1%8F_%D0%B7%D0%BC%D1%96%D0%BD-FFB03A?style=for-the-badge&logo=readthedocs&logoColor=111216)](CHANGELOG.md)
[![Повідомити про баг](https://img.shields.io/badge/Issues-%D0%9F%D0%BE%D0%B2%D1%96%D0%B4%D0%BE%D0%BC%D0%B8%D1%82%D0%B8_%D0%BF%D1%80%D0%BE_%D0%B1%D0%B0%D0%B3-E60039?style=for-the-badge&logo=github)](https://github.com/MultiVisual/sotf-visual/issues/new)
[![Third-Party](https://img.shields.io/badge/Credits-Third--Party-1E1F26?style=for-the-badge)](THIRD-PARTY.md)

</div>

---

<div align="center">
  <sub>Неофіційний фанатський проєкт — не пов’язаний з Endnight Games або Newnight. Іконки: <a href="THIRD-PARTY.md">Font Awesome Free</a> (SIL OFL 1.1).</sub>
</div>
