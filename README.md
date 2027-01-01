# Skindicate

Your own tattoos in the game, for Lucia and Jason. PC, runs on the mod loader [VISE](https://github.com/letilav0/VISE). Drop a picture into a folder, press T in the game, drag it on the body.

![Skindicate](docs/banner.png)

[English](#english) | [Русский](#русский) | [Download](https://github.com/reyjendiz/skindicate/releases/latest)

## English

- Any picture on a white or transparent background: png, jpg, webp, bmp. The background goes by itself.
- Drag, size, tilt, black and white, transparency, layers, several tattoos at once: back, chest, arms, legs, face.
- One picture for the whole body, drawn on a ready sheet.
- Tattoos wrap round the body, and they are still there after a restart.
- The same menu in a window without the game, so you can prepare everything beforehand.
- 130 tattoos inside. English and Russian.

![In the game](docs/game.jpg)

![The program without the game](docs/app-lucia.png)

### Install

Close the game first. Single player, game build 1.0.2.1.

**Setup (easier).** Download `Skindicate-1.0.8-Setup.exe` from [releases](https://github.com/reyjendiz/skindicate/releases/latest) and run it.

1. Choose the folder of your launcher, the one with `tequila.exe`, `vodka.exe` or another loader.
2. Press Next. If the mod loader [VISE](https://github.com/letilav0/VISE) is missing or old, the setup downloads the official 1.2.2 and installs it.
3. Wait while the tattoos are prepared, 1 to 4 minutes.
4. Start the game and press T.

**Portable.** Install VISE 1.2.2 or newer yourself, unpack `Skindicate-1.0.8-portable.zip` into the folder of the launcher (where `vise_core.dll` is), run `Skindicate\Add to game.cmd`, then start the game and press T.

Windows may say that the publisher is unknown, because the files are not signed. Their SHA-256 are in `SHA256SUMS.txt`, the whole source is here.

### How to use

| | |
|---|---|
| T | open the menu in the game |
| LMB | drag a tattoo, or turn the body beside it |
| RMB | take a tattoo off, or move the view |
| Wheel | size of the tattoo, or zoom |
| Arrow keys | move the chosen tattoo by 2 mm, with Shift by 1 cm; the same arrows are in the menu |
| B&W, Transparency | on the chosen tattoo: takes the colours out, lets the skin show through |
| F | fly and look around with the game's camera (W S A D, Q E) |
| Layers | what lies over what, hide, delete |

Your pictures go into `Skindicate\Any place`, or drop them onto the window of `Skindicate.exe`. The menu notices them while the game runs. For a tattoo that must land exactly where it was drawn, use the sheets from `Templates` and put the result into the folder of that body part. More in `How to use.txt`.

### How it is made

The game already has its own tattoos. The plugin (C++, runs on VISE) wears those same items, but shows your picture in their place, so light and skin work as they do in the game. A small converter (Python, packed into an exe) removes the background, makes the ink look like ink and writes the picture in the game's texture format. The menu draws a figure of its own and works out where each point of the picture lies on the skin.

### Why not

- **No nudity.** The figure in the menu is a smooth mannequin without details, and there are no nude skins or models here. This is a mod about tattoos, and a plain body shows them best.
- **No game files.** Models and textures belong to its authors, so I made the figure myself, after the proportions of the body. The converter reads one file of your own copy and changes nothing in it.
- **No pictures from Pinterest.** They have authors who did not agree to it. Inside are public domain drawings and my own. Your folder is your business.
- **No online.** Only single player.
- **40 new pictures per session.** The game reads its list of textures at the start, so the mod keeps 40 spare places. The rest come after a restart.

### Known limits

- Played only on Tequila Native. The setup accepts other launchers that work with VISE, but I have not tried them.
- Only build 1.0.2.1. On another build the plugin does not load and says so in `vise.log`.
- A tattoo may still be cut between the face and the neck, deep in the armpit and in a few places where the game's skin texture ends. Move it a little.

### Remove

Windows settings, Apps, Skindicate. Your own pictures stay. VISE stays too, other mods may need it. Portable: delete `plugins\my_tattoo.asi`, `Skindicate` and `mods\textures\my-tattoos`.

### Build

`python build.py` (Visual Studio 2022 with C++, Python 3.12 with `pillow numpy pyinstaller`, Inno Setup 6). Keep the folder's path short.

## Русский

Свои тату в игре, для Люсии и Джейсона. ПК, работает на загрузчике модов [VISE](https://github.com/letilav0/VISE). Кидаешь картинку в папку, жмёшь T в игре и перетаскиваешь её на тело.

- Любая картинка на белом или прозрачном фоне: png, jpg, webp, bmp. Фон убирается сам.
- Двигать, менять размер, наклонять, делать чёрно-белой, настраивать прозрачность, слои, несколько тату сразу: спина, грудь, руки, ноги, лицо.
- Одна картинка на всё тело, по готовой разметке.
- Тату ложатся по форме тела и остаются после перезапуска.
- То же меню в отдельном окне без игры, можно всё подготовить заранее.
- 130 тату внутри. Английский и русский.

### Установка

Сначала закрой игру. Одиночная игра, версия 1.0.2.1.

**Установщик (проще).** Скачай `Skindicate-1.0.8-Setup.exe` из [релизов](https://github.com/reyjendiz/skindicate/releases/latest) и запусти.

1. Выбери папку лаунчера, в которой лежит `tequila.exe`, `vodka.exe` или другой загрузчик.
2. Жми «Далее». Если загрузчика модов [VISE](https://github.com/letilav0/VISE) нет или он старый, установщик сам скачает официальный 1.2.2 и поставит.
3. Подожди, пока готовятся тату, от 1 до 4 минут.
4. Запусти игру и нажми T.

**Портативная.** Поставь VISE 1.2.2 или новее, распакуй `Skindicate-1.0.8-portable.zip` в папку лаунчера (где `vise_core.dll`), запусти `Skindicate\Add to game.cmd`, потом игру, и нажми T.

Windows может написать, что издатель неизвестен: файлы не подписаны. Их SHA-256 лежат в `SHA256SUMS.txt`, весь код здесь.

### Как пользоваться

| | |
|---|---|
| T | открыть меню в игре |
| ЛКМ | тянуть тату, а рядом с телом крутить персонажа |
| ПКМ | снять тату или сдвинуть вид |
| Колесо | размер тату или приближение |
| Стрелки | сдвинуть выбранную тату на 2 мм, с Shift на 1 см; такие же кнопки есть в меню |
| Ч/Б, Прозрачность | у выбранной тату: убрать цвет, сделать бледнее |
| F | полёт и обзор камерой игры (W S A D, Q E) |
| Слои | что поверх чего, спрятать, удалить |

Свои картинки клади в `Skindicate\Any place` или бросай на окно `Skindicate.exe`. Меню замечает их прямо во время игры. Если тату должно лечь ровно туда, где нарисовано, возьми разметку из `Templates` и положи готовое в папку этой части тела. Подробнее в `Как пользоваться.txt`.

### Как это сделано

В игре уже есть свои тату. Плагин (C++, работает на VISE) надевает эти же предметы, но показывает на их месте твою картинку, поэтому свет и кожа работают как в игре. Небольшой конвертер (Python, собран в exe) убирает фон, делает краску похожей на тату и пишет картинку в формате текстур игры. Меню рисует свою фигуру и считает, куда на коже попадает каждая точка рисунка.

### Почему чего-то нет

- **Нет наготы.** Фигура в меню это гладкий манекен без деталей, голых скинов и моделей тут нет. Мод про тату, а их лучше всего видно на простом теле.
- **Нет файлов игры.** Модели и текстуры принадлежат её авторам, поэтому фигуру я сделал сам, по пропорциям тела. Конвертер читает один файл из твоей копии игры и ничего в ней не меняет.
- **Нет картинок с Pinterest.** У них есть авторы, и согласия они не давали. Внутри рисунки из общественного достояния и мои. Что класть в свою папку, решаешь ты.
- **Нет онлайна.** Только одиночная игра.
- **40 новых картинок за запуск.** Список текстур игра читает при старте, поэтому мод держит 40 запасных мест. Остальные появятся после перезапуска.

### Что знать заранее

- Играл с ним только на Tequila Native. Установщик принимает и другие лаунчеры, которые работают с VISE, но я их не пробовал.
- Только версия 1.0.2.1. На другой плагин не загрузится и напишет об этом в `vise.log`.
- Тату может обрезаться между лицом и шеей, глубоко в подмышке и местами там, где кончается текстура кожи в игре. Сдвинь его немного.

### Удалить

Параметры Windows, Приложения, Skindicate. Свои картинки останутся. VISE тоже останется, он может быть нужен другим модам. Портативную: сотри `plugins\my_tattoo.asi`, `Skindicate` и `mods\textures\my-tattoos`.

## License

[MIT](LICENSE). What is not mine is listed in [THIRD-PARTY.md](THIRD-PARTY.md). Not connected with the makers of the game.
