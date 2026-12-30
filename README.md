# PCBS2.PhotoStudio

![Camera on an orange background](src/Resources/Banner.png)

## Project Overview

Adds a photo studio to PC Building Simulator 2. It opens from the pause menu and combines a free camera with a control panel and photos in up to 8K.

PCBS2.PhotoStudio is a native addon for PCBS2.XPL. It moves the game's own camera only while a frame is rendered and puts it back afterward, so the image keeps the quality and effects of the game and the player stays where they are.

## Features

- "Photo Studio" entry above "Options" in the pause menu, plus a key for a quick start. If the buttons would not fit, they become slightly lower.
- Control panel in the design of the game for the camera, the scene, image effects, lights, camera paths and photos
- Depth of field with aperture and focus guide, color and tone settings, vignette, film grain and chromatic aberration
- Up to four movable spotlights with adjustable brightness, beam angle, color and shadows
- Photos as PNG files in screen resolution, 4K or 8K, without the interface
- Free movement without collision or distance limits
- Field of view, roll, speed and optional smoothing
- Freezing the game, hiding the interface, composition grid
- Nine camera positions with optional smooth transitions
- Smooth camera paths through up to 18 points with stops, speeds and adjustable curves
- Camera paths saved as MP4 videos with up to 4K and 60 frames per second
- All languages of the game: English, French, Russian, German, Portuguese, Japanese, Chinese (Simplified), Spanish, Korean and Polish
- All keys can be changed

## Requirements

- PC Building Simulator 2 (developed against version 1.18.01, Epic Games Store, 64-bit)
- PCBS2.XPL 1.0.6 or later: https://github.com/PCBSPartCreator/PCBS2.XPL

## Installation

1. Install PCBS2.XPL.
2. Close the game.
3. Extract the release archive into the game folder. The result is `addons\PCBS2.PhotoStudio\PCBS2.PhotoStudio.dll`.
4. Start the game, load a save, open the pause menu and choose "Photo Studio", or press F8.

An update replaces only the DLL and the documentation. Settings, camera positions and photos are kept.

### Uninstallation

Close the game, move your photos and videos out of the folders `Photos` and `Videos` in `addons\PCBS2.PhotoStudio` and delete the folder `addons\PCBS2.PhotoStudio`. The addon does not change game files or save games.

## Usage

Open the pause menu and choose "Photo Studio", or press F8. The control panel on the right has four pages: "Camera", "Effects", "Light" and "Video". The cursor operates the panel; hold the right mouse button to look around, or hide the panel with Tab.

The game receives no keyboard, mouse or controller input while the Photo Studio is active. By default, the game is frozen and its interface is hidden. `FreezeGameOnEnable` and `HideHUDOnEnable` change this.

With the panel and the interface of the game hidden, no messages appear, so the screen stays clean for recordings.

The Photo Studio ends by itself when the game loads, pauses, or changes its scene, camera or activity.

### Photos

Photos are rendered in the full selected resolution, also when DLSS is enabled in the game, and saved as PNG files in `addons\PCBS2.PhotoStudio\Photos`. They show what the camera sees, without the panel, the grid, the drawn lamps, the drawn camera path, the focus guide and the interface of the game. 4K and 8K set the height to 2160 and 4320 lines, the width follows from the shape of the screen.

The game stops for a moment while a photo is rendered and saved. In 8K this can take about 20 seconds, depending on the graphics card. For 8K, about 11 GB of graphics memory are recommended on a 16:9 screen. With less memory, a warning appears when you select 8K and before every photo: the photo can take much longer or fail, and the game can crash. Save your game first and close other programs that use the graphics card.

### Image Effects

The "Effects" page of the panel changes the image on the screen and in photos. All values start at the look of the game. Scroll with the mouse wheel to see all settings.

| Setting | Effect |
| --- | --- |
| Depth of field | Blurs everything in front of and behind the focus distance |
| Focus distance | Distance from the camera to the sharp area, 0.1 to 30 m |
| Aperture | f/1.4 to f/22. A small number gives a strong blur and a short sharp area, as with a real lens |
| Focus guide | Draws two white lines on the objects where the sharp area starts and ends. They follow the focus distance and the aperture. Photos do not contain them |
| Exposure | Brightness in stops. +1 doubles the light |
| Contrast, Saturation | -100 to 100. A saturation of -100 gives a black and white image |
| Highlights, Shadows | Brightness of the bright and the dark areas |
| Color temperature | Negative values are cooler, positive values are warmer |
| Tint | Negative values are greener, positive values are more magenta |
| Vignette | Darkens the corners of the image |
| Film grain | Adds the noise of a film |
| Chromatic aberration | Adds color fringes toward the edges of the image |

The effects end with the Photo Studio. Their settings are kept until the game is closed.

### Lights

The "Light" page of the panel adds up to four spotlights. Choose a number and switch the light on. It appears in front of the camera.

A drawn lamp with a number shows the position of every light. The selected one also shows its direction, its beam angle and its color. The drawing is only visible on this page and never in photos. A lamp very close to the camera is not drawn.

A new light can be moved at once with the same keys as the camera. Hold the right mouse button to turn it. Press L or use the switch "Move light" to control the camera again.

| Setting | Effect |
| --- | --- |
| Brightness | 40 % is about as bright as a strong lamp of the workshop |
| Beam angle | Width of the light cone, 10 to 150 degrees |
| Hue, Saturation | Color of the light, shown in the sliders. A saturation of 0 % is white |
| Shadows | Objects cast shadows in this light |
| Move light | The movement keys and the mouse control the light instead of the camera |
| Move light to camera | The light takes the position and the direction of the camera |

The lights end with the Photo Studio. They return with the next start in the same scene until the game is closed.

### Camera Paths and Videos

The "Video" page of the panel moves the camera through several points and saves the movement as a video.

1. Move the camera to the first view and press N or "Add point". Repeat this for every view.
2. Set the duration, 1 to 60 seconds for the whole path.
3. Press K or "Play / stop". K or Escape stops the camera before the end.

A white line shows the path with its numbered points and a short line for every view direction. It is only visible on this page.

#### Adjusting the Path

Click a number to select a point. All of these settings belong to the selected point:

- "Go to point" moves the camera there. "Use current view" replaces the point with the view of the camera.
- "Move point" or L lets the movement keys move the point instead of the camera. The right mouse button turns it. The line follows immediately.
- "Insert point" adds a point halfway to the next one, ready to be moved. Use it to lead the path around a wall or an object.
- "Hold" stops the camera at the point for up to 10 seconds.
- "Speed at point" slows the camera down while it passes. It always stops at the first and the last point.
- "Curve" sets how round the way from the previous point to this one is. At 100 % it is a smooth bend, at 0 % a straight line. A new point is already selected, so you can change the curve right after adding it. Less curve helps when the path swings into a wall.

Holding and slowing down add time to the duration. The title of the page shows the complete time.

The camera also changes the rotation, the roll and the field of view between the points. It does not avoid walls and objects by itself, and the line is also visible through them. The effects and lights stay as they are set. The focus distance does not follow the path.

A path belongs to its scene and is kept until the game is closed.

#### Saving a Video

"Save as MP4" records the path with 60 frames per second in screen resolution or 4K. 8K is only available for photos. The files are in the folder `Videos` beside the addon.

The game renders every frame separately, so the video is smooth even if the recording takes longer than the path. The screen shows only the progress during that time. Escape cancels the recording and deletes the incomplete file. Unfreeze the game with P before the start if fans and lighting should move.

Videos use H.264 and the encoder of Windows. They have no sound. Windows N needs the Media Feature Pack.

### Camera Positions

A camera position stores the position, the rotation including roll, the field of view and the scene. It can only be loaded in the scene in which it was saved. With `Persistent=true`, camera positions are kept in `PCBS2.PhotoStudio.bookmarks.ini`.

`SmoothTransition=true` moves the camera to its new position within `TransitionDuration` seconds. Movement and rotation are ignored during that time.

## Controls

All keys can be changed in the INI file. These are the defaults:

| Key | Action |
| --- | --- |
| F8 | Start or close the Photo Studio |
| W, A, S, D | Move |
| E, Q | Move up, down |
| Right mouse button + mouse | Look around while the panel is visible |
| Mouse | Look around while the panel is hidden |
| Tab | Hide or show the panel |
| F9 | Take a photo |
| G | Hide or show the grid (rule of thirds) |
| Left Shift, Left Ctrl | Move faster, slower |
| Mouse wheel | Change the movement speed |
| Z, C | Roll left, right |
| X | Reset roll |
| R | Return to the start position |
| L | Switch between moving the camera and the selected light or path point (pages "Light" and "Video") |
| N | Add the current view to the camera path |
| K | Start or stop the camera path |
| H | Hide or show the HUD (interface of the game) |
| P | Freeze or resume the game |
| Plus, Minus | Change the field of view (main keys or numpad) |
| Backspace | Reset the field of view |
| Ctrl+1 to Ctrl+9 | Save a camera position |
| 1 to 9 | Load a camera position |
| Escape | Close the Photo Studio |

A list at the lower left shows the most important keys while the panel is visible.

Letters refer to the key label. On a German keyboard, `RollLeft=Y` places the roll keys next to each other. On a French keyboard, set the movement keys to Z, Q, S and D and move the actions that use these letters by default.

## Configuration

`addons\PCBS2.PhotoStudio\PCBS2.PhotoStudio.ini` is created at the first start. Changes take effect after a restart of the game. The file describes the less obvious settings and lists all key names.

- Decimal values accept a point or a comma.
- A missing or invalid value falls back to its default. The log names it.
- If two actions share a key, the first one in the file keeps it. The other one returns to its default key, or is disabled if that key is also taken.
- `None` removes a key. `ToggleKey` cannot be removed.
- Deleting the file restores all defaults.

`RestoreCameraOnDisable` only decides where the next session starts. The game camera is always restored.

Smooth times state how long the camera needs to cover about 95 percent of a change.

The pause menu entry, the panel and the messages follow the language selected in the options of the game. Unknown languages show English.

## Building from Source

Requirements: Visual Studio 2022 or later with the "Desktop development with C++" workload, the MSVC v143 toolset and a Windows 10 or 11 SDK.

Open `PCBS2.PhotoStudio.sln` and build `Release|x64` or `Debug|x64`. The project files can also be built directly:

```
msbuild src\PCBS2.PhotoStudio.vcxproj -p:Configuration=Release -p:Platform=x64
```

The DLL is written to `build\Release` or `build\Debug`. `PCBS2.PhotoStudio.Tests.exe` in the same folder checks the parts that do not need the game: camera motion, camera paths, video encoding, panel, configuration, camera positions and translations.

## Dependencies

| Dependency | Use | License |
| --- | --- | --- |
| [PCBS2.XPL](https://github.com/PCBSPartCreator/PCBS2.XPL) | Loads the addon and provides the hook service. Its interface header is included as `src/External/xpl_api.h` | MIT, see `src/External/LICENSE-PCBS2.XPL.txt` |
| Windows Media Foundation | H.264 encoder for videos, part of Windows | |

No other libraries are needed.

## Troubleshooting

The log is `addons\PCBS2.PhotoStudio\PCBS2.PhotoStudio.log`. It is replaced at every start.

- **F8 has no effect:** Check that the log contains `Ready.` If there is no log, check the log of PCBS2.XPL.
- **The pause menu has no "Photo Studio" entry:** Use F8. The log names the missing part of the game.
- **The panel has a plain look:** The menus of the game changed. The panel still works; the log names the missing part.
- **The panel has no "Effects" or "Light" page:** The graphics functions of the game changed. The log names the missing part.
- **"Photo Studio unavailable":** The message states the reason. The Photo Studio does not start in the main menu, while loading or while the game is paused.
- **A key does nothing:** Look for a key conflict in the log.
- **The mouse is too fast or too slow:** Change `MouseSensitivity`.

For a bug report, set `VerboseLogging=true`, repeat the problem and attach the log.

### Compatibility

- The addon does not depend on PCBS2.ModelLoader and shares no hooked methods with it.
- Another addon that hooks the same methods prevents the Photo Studio from starting. The log names the method.
- Classes, methods and fields are found by name. If a game update removes one of them, the addon stays inactive and writes the reason to its log.

## Known Limitations

- Rooms, lights and LEDs follow the game's visibility system. Areas that the game never shows to the player can be empty or unlit.
- Depth of field blurs glass and other transparent surfaces according to the objects behind them.
- Strongly blurred lights can look slightly grainy. The preview shows more grain than a photo in 4K.
- The lines of the focus guide can look slightly soft when the blur is strong.
- Many shadows from bright lights at the same time can become coarser because they share the shadow memory of the game.
- Sound is still heard from the position of the player.
- Interactions and interface animations that depend on input pause while the Photo Studio is active. Simulated computers keep running.
- Freezing stops everything that uses the game time. Animations with their own clock can continue.
- Hints attached to objects in the world keep their place on the screen. Hide the interface of the game for recordings.
- A jump to a distant position can show traces of the previous image for a moment, caused by temporal image filters.
- Rendering becomes less precise several kilometers away from the origin.
- The Photo Studio needs a keyboard and a mouse. The pause menu entry cannot be selected with a gamepad.
- Key names, the INI file and the log are only available in English.

## Credits

- PCBS2.PhotoStudio and its pause menu banner by anonymus637
- PCBS2.XPL by anonymus637 provides the addon interface and the hook service

## License

Copyright (C) 2026 anonymus637

PCBS2.PhotoStudio is licensed under the GNU General Public License v3.0. The full text is in the file [LICENSE](LICENSE). `src/External/xpl_api.h` comes from PCBS2.XPL and is available under the MIT License.

This is an unofficial fan project. It is not affiliated with or endorsed by the developers or publisher of PC Building Simulator 2. No game files are included.
