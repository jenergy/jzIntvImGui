------------
# jzIntvImGui
------------

Welcome to jzIntvImGui! It's an all-in-one powerful Dear ImGui interface which allows you to manage your collection of Intellivision games, offering an easy and immediate way to select and play a specific game through the magic of jzIntv. You don't need to have jzIntv as external program, since it is integrated in the product.

jzIntvImGui runs on:
- Windows (64 bit)
- Linux
- Android (5.1 or later)
- Nintendo Switch (homebrew)

All of them are built from the same sources, in this branch.

This is the main interface Window, showing the list of games.

![image](https://user-images.githubusercontent.com/57037540/140431278-7e9b8dd6-7624-4d98-9f5f-44df017e034a.png)

An item is GREEN when the program found the rom file related to a game configured in the internal database, by CRC32 match.

An item is RED when the program DIDN'T find the rom file related to a game configured in the internal database, by CRC32 match.

An item is YELLOW when the program found a rom file with a not configured CRC32.

The internal database knows about 380 games (440 rom versions, by CRC32), and most of them have a screenshot, a box and an overlay of the controller: they are shown in the three tabs of images (Screenshot, Box, Overlay). As on the Intellivision Sprint, the images of the selected game go round by themselves every 5 seconds, with a fade (option "Show the images in turn"); a tab chosen by hand stops them for that game.

Many games come with the files of the Intellivision Sprint next to the ROM, with the name of the game: "<name>.json" (name and description), "<name>_snap1.png" (a screenshot), "<name>.png" (the box) and "<name>_big_overlay.png" (the overlay). When jzIntvImGui finds them it asks once whether to import them, and the "Sprint files..." button of the General options asks again: only what is missing is filled (nothing is replaced), the images are copied into the folders of the images, and a game that is not in the database is added to it, with the name of its .json.

The same view is available on android too when device orientation is landscape

![image](https://user-images.githubusercontent.com/57037540/140434140-7e401212-87a6-4f5f-92ef-747a3abfa361.png)

While in portrait mode you'll have only the list of games: a tap starts a game, while a finger held on a game for half a second only chooses it (for example to change its options)

![image](https://user-images.githubusercontent.com/57037540/140434219-e99a8593-47e6-497f-82e0-be5e0d2ce4bf.png)

Obviously, you have to choose the folder containing roms (and bioses) of your collection: exec.bin and grom.bin are always needed, ecs.bin for the ECS games. By default, the program will search them in the "Roms" folder located in the resources folder, but you can change it by browsing your file system.
You can change this and other configurations in the "General options" section
![image](https://user-images.githubusercontent.com/57037540/167163743-79e2f43b-1768-48ec-b872-3dd370688c8e.png)

For Desktop ports (Windows and Linux), you can choose to use an external jzIntv instead of the embedded one. It must be located in the same path of the application, and executable must be called "jzintv.exe" for Windows (case insensitive) and "jzintv" for Linux (case sensitive)

You can also configure single-game Options:

![image](https://user-images.githubusercontent.com/57037540/140432073-f77d5a37-4b2e-493e-a055-d36330cad0ee.png)

If a game does not exist in the internal database, you can add it

![image](https://user-images.githubusercontent.com/57037540/140432423-a89759cd-8fac-45f3-9d41-c747803bc7e2.png)

After saving your data, you'll have your game into database

![image](https://user-images.githubusercontent.com/57037540/140432979-d19eadeb-18f6-4fce-ba6d-31e34014179f.png)

![image](https://user-images.githubusercontent.com/57037540/140433366-6522c3c0-9052-486b-8880-269b4d7797d3.png)

### Game controllers
The whole interface can be used with a game controller (on the Nintendo Switch, with its own controllers):
  - D-pad or left stick: move in the list of games
  - A: start the selected game
  - L / R: the previous / the next tab (of the images, and of the Options); on a keyboard Shift+Tab / Tab
  - Start (+ on the Nintendo Switch): open the Options; B closes them
  - Right stick: scroll the description

The Options and the file dialog can be used with the controller too.
During a game, the buttons are the ones of the keyboard hack file of the game (see "Configs" below).

### Save states
During a game you can save its state, and load it back later:
  - Windows and Linux: F2 saves, F3 loads
  - Android: SAVE and LOAD buttons on the screen
  - Nintendo Switch: L+ZL saves, R+ZR loads

There is one save for every game, in the "Saves" folder of the resources. A short message on the game screen tells when the state is saved or loaded. A save of another game, or of an older version, is refused, and the game goes on.

### Start a game directly
On Windows, Linux and Nintendo Switch, the program starts a game at once, without the list, when it gets the rom file as argument:

     jzIntvImGui "4-tris.rom"

The game uses its settings of the list (found by CRC32), and the program ends with the game. The file is looked for as written (full path, or relative to the current folder), then in the roms folder. If something goes wrong (for example, the rom is not found), a message box tells why.
On the Nintendo Switch, this is how a forwarder in the HOME menu starts a single game (see Execution notes).

### Android
In order to play, on Android devices by default you'll have all the needed buttons on the screen

![image](https://user-images.githubusercontent.com/57037540/140434457-d56ea511-f4a7-48ac-8042-71b0b9815668.png)

When a game has an overlay, the 12 keys of the keypad show their piece of it (option "Show overlays on the keypad", which can also be changed for a single game).

And if needed, there's a realistic ECS Keyboard too

![image](https://user-images.githubusercontent.com/57037540/140434559-3776fad6-e428-409f-a9d9-4178b3d2f38d.png)

If Android closes the app while it is in background during a game, the game is saved: at the next start, the app asks if you want to resume it.

Next to the gear of the configuration there is a second button (three dots and lines): it opens a list of four boxes, "Disc", "Actions" (pause, quit, reset, save, load, P1/P2, ECS keyboard, screenshot), "Keypad" and "Side buttons". A group without its tick is hidden in every game: for example, on a device with buttons of its own, you can keep only the keypad. The game is paused while the list is open (a game that was already paused stays paused), and the back key closes it. The same four boxes are in the General options ("Show disc", "Show actions", "Show keypad", "Show side buttons"). The configuration mode always shows all the controls, so that they can be placed.

JzIntvImGui allows to change property of every control (size, position, transparency ecc..), and to save current configuration as default, or to save it only for the actual game

![image](https://user-images.githubusercontent.com/57037540/140434794-9205a5d5-d29e-48d9-aacd-62bf46430879.png)

The left section of the configuration bar contains these buttons:
  - Select previous control
  - Select next control
  - Reset selected control to default values
  - Hide/show selected control
  - Increase transparency
  - Decrease transparency
  - Save actual configuration as default
  - Save actual configuration just for selected game
  - X-Flip controls

The right section of the configuration bar contains a disc-style configuration switches:
  - Decrease width of selected control
  - Move up selected control
  - Increase width of selected control
  - Move left selected control
  - Move right selected control
  - Decrease height of selected control
  - Move down selected control
  - Increase height of selected control

-----------------
# Technical notes

### Resources Folder

Included in the package there's the "resources" folder, containing all the images and configuration files used (and usable) by the program.
It is composed by these subfolders:

- #### Configs 
Keyboard hack files and palette files to pass as parameters to jzIntv. "hackfile_nintendo_switch.cfg" is made for the Nintendo Switch controllers, "hackfile_firetv.cfg" for the remote of the Amazon Fire TV sticks. The other ones come from the previous versions: "hackfile_android.cfg" and "hackfile_atlantis_android.cfg" for a MOGA joypad on Android, "hackfile_atlantis_nintendo_switch.cfg" for Atlantis on the Nintendo Switch, "hackfile_destkop.cfg" for the Ultimate PC Interface, "hackfile_move_and_shoot_nintendo_switch.cfg" from the first Nintendo Switch version. In the Options, the "?" next to "Keyboard hack file" explains them, with a link to a guide on how to write one: https://retropie.org.uk/docs/Mapping-a-Controller-for-Intellivision/
To change one of these files, save it with a name of its own: a new version of the program brings its own files with these names. On Android the app replaces the ones it changed, keeps your old file next to it as "<name>.bak" and tells you which ones; on Windows, Linux and Nintendo Switch, copying a new package over the old one overwrites them.
- #### Fonts
Ttf and otf fonts file you can use in the interface.
- #### Images
Images used by the interface. All image formats are supported.
- #### Images/Screenshots 
Screenshots of the games, shown in interface. When you get a screenshot during jzIntv emulation (by default by F11 key), it will be moved in this folder.
- #### Images/Boxes
Box images of the games, shown in interface.
- #### Images/Overlays
Overlays of the controller for the games, shown in interface (and on the keypad, on Android).

  Many games come with the files of the Intellivision Sprint, next to the ROM and with the name of the game: their images work in jzIntvImGui too. Copy "<name>.png" (the box) into "Images/Boxes", "<name>_snap1.png" (a screenshot; "_snap2" and "_snap3" are other ones) into "Images/Screenshots" and "<name>_big_overlay.png" (the overlay, of any size) into "Images/Overlays", then choose them in the "Game" tab of the Options. The description is in "<name>.json". The other files ("_small", "_overlay", "_qrcode") are not needed.
- #### Images/Interface
Support images for the interface.
- #### Images/Controls
Images used in Android as buttons, in order to play with touch screen of the device.
- #### Roms
The default folder of roms and bioses.
- #### Saves and Jlp
Made by the program: the save states, and the flash memory of the JLP games (for example, the high scores). The flash memory of a game is saved by itself when its box "Save JLP (automatic name)" is ticked in the "Game" tab (it is, in the database, for the games that use it), or when the ".cfg" file of the game asks for it ("jlpflash" in its [vars]): no "--jlp-savegame" is needed in the parameters.

Feel free to replace/add your custom files in any of those folders. :blush:
With the exception of Android, this "resources" folder must be located in the same folder of executable file, and the program must be started from that folder (it is its current folder). In Android devices instead, this folder will be written inside the folder "jzIntvImGui", automatically created in the root of the internal SD of the device once app is executed for the first time.

### Configuration file
All configuration options are read and wrote from/to the configuration file, called "jzIntvImGui.ini", next to the "resources" folder. Every parameter is managed directly in the interface, so you don't need to edit it manually.
The package has "jzIntvImGui.default.ini" (the game database, valid on every device): when there is no "jzIntvImGui.ini", the program copies it as "jzIntvImGui.ini" (the default file stays as it is), and from then on every device has its own. Since the package has no "jzIntvImGui.ini", installing a new version over the old one never overwrites it.
So, after an update, the program keeps your settings and your games as they are, and when it starts it adds to your "jzIntvImGui.ini" the games of the new database that it does not have yet; the games you already had get the images and the description of the new database where theirs are empty (once for every new database: a field you empty yourself stays empty). To get the whole new database (also the new descriptions, images and overlays of the games you already had), with the default settings:
- Windows, Linux and Nintendo Switch: rename or delete your "jzIntvImGui.ini" before starting the program (or put the new version in a new folder): it will be made again from "jzIntvImGui.default.ini". Copying the package of 2.3.7 or older, you got "jzIntvImGui.ini" directly: copying 3.0.0 over it, the old one stays.
- Android: uninstall the old version and install the new one. When the app asks for the permission to read your files and finds a previous "jzIntvImGui.ini", it asks if you want to overwrite it or keep it: "Overwrite" takes the new database, and keeps the old file as "jzIntvImGui.ini.bak"; "Keep" keeps your file, with the new games added.

### Libraries
jzIntvImGui uses Dear ImGui 1.93.0, SDL2 2.32.10, ImGuiFileDialog 0.6.8 and stb_image 2.30. The embedded jzIntv is the 20200822 version, with fixes and some additions (save states, TutorVision, 4:3 aspect ratio option...).
The libraries are in "app/libs", the embedded jzIntv in "app/src/main/cpp/jzintv": there, every change made for jzIntvImGui is marked by a "jzIntvImGui" comment.

-----------------
# Hackish behaviours for Android

JzIntvImGui offers by default all the configuration you may need to play with your games on Android. You have all the controller numbered buttons, clear and enter buttons, side buttons, for both left and right controllers. The program also provides useful buttons to pause, reset and quit emulation, to save and load the state, buttons for change player, get a screenshot and show Ecs keyboard.
But, if you wish, you can override standard behaviour of every button, or you can also add custom buttons producing jzIntv events not 'included' by default.
For example, you can add a button generating the "AVI" event, in order to record a VIDEO of your game.
Or, you can decide that in a particular game, side buttons would behave as volume up and volume down.

Well, actually this can be done only by manual editing the configuration file "jzIntvImGui.ini". This file structured with the typical key-value pair management, and it is composed in three different sections:

- General section, starting with string "[General]"
- Controls section, starting with string "[Controls]". This is available only in Android.
  This section is composed by several sub-sections, one for every single control having at least one property not standard.
- Games section, starting with string "[Games]". 
  This section is composed by several sub-sections, one for every single game.

Example:

     [General]
     option1=value1
     option2=value2

     [Controls]
     [-- Named Control 1 -- ]
     option1=value1
     option2=value2

     [-- Named Control 2 -- ]
     option1=value1
     option3=value3

     [Games]
     [-- CRC32 GAME 1 -- ]
     option1=value1
     option2=value2

     [-- CRC32 GAME 2 -- ]
     option3=value3
     option2=value2

You can open ini file to see all standard options.

These are the override options instead
- ##### control_file_name_released
defines the name of the image to use for a control when it's not pressed
- ##### control_file_name_pressed
defines the name of the image to use for a control when it's pressed
- ##### control_override_event
defines the name of the jzIntv event to send when pressed

If you want to override / create new behaviours for all games, you have to edit Controls section.
For example, you want to use your own custom image for a control. You have to put your image in the Images/Controls folder, then in the Controls section you can add:

     [Controls]
     [PD0L_KP1__L]
     control_file_name_released = indy-style.png

Here you are:

![image](https://user-images.githubusercontent.com/57037540/140439159-81ec6afe-dee4-4bcc-813f-ccbd005ee876.png)

If you want to override / create new behaviours for a single specific game, you have to edit file in the specific game section which is a subsection of "Games"
For example, for a particular game you want to override the KP1 event in order to get a screenshot.<br/>
In this case, you'll have to change a little the name of the property:

     [Games]
     [0x604611C0]
     ....
     control_override_event_PD0L_KP1__L = SHOT

Here you are:

![image](https://user-images.githubusercontent.com/57037540/140439733-e52e18a8-752b-4958-9fb3-9802ded8d086.png)

The 'L' stands for left layout, and if you flip the screen, Indy vanishes

![image](https://user-images.githubusercontent.com/57037540/140439998-38777cc0-ad55-47ff-bb63-032158208030.png)

If you want to have the same behaviour also for the other layout, repeat with 'R' :smiley:

-------------------------
# Execution notes

-------------------
#### Windows
Provided "bin" folder contains all the needed files. jzIntvImGui.exe is a 64 bit program, and it needs nothing else to be installed.

-------------------
#### Linux
jzIntvImGui needs SDL2 and OpenGL to be executed. In a Debian GNU/Linux distro, you can install them (as superUser) with commands:

     sudo apt-get --assume-yes update 
     sudo apt-get --assume-yes install libsdl2-2.0-0 libgl1

Then start it from its folder:

     cd bin
     ./jzIntvImGui

The provided executable is built on a recent distro: if it does not start on yours, build it as described in the Development notes.

-------------------
#### Android
Just install the apk file (Android 5.1 or later).
At the first start, the app asks for the permission to read your files (on Android 11 and later, "All files access": needed to read your roms in any folder).
If Android refuses to install it over an older version, uninstall the old one first: the "jzIntvImGui" folder of the internal SD, with your configuration, stays where it is.
If a game cannot start (for example because of a wrong line in a keyboard hack file), the app shows what jzIntv says; all the messages of jzIntv are in "jzintv.log", in the "jzIntvImGui" folder (made again at every start of the app).

-------------------
#### Amazon Fire TV
The same apk runs on the Amazon Fire TV sticks (install it with adb, after turning on "ADB debugging" in the Developer options). There is no touch screen, and the remote reaches the program sometimes as a game controller, sometimes as a keyboard: "hackfile_firetv.cfg" (in "resources/Configs") maps both. In the General options choose it as keyboard hack file, and turn off "Show on-screen controls". In the list the Menu button opens the Options, but there the remote cannot move from field to field: Back, or Menu again, closes them without saving. To change the options write these lines in the [General] section of "jzIntvImGui.ini":

     keyboard_hack_file = hackfile_firetv.cfg
     mobile_show_controls = 0
     mobile_show_configuration_controls = 0

During a game, with "hackfile_firetv.cfg":

```
D-pad                  --> Disc
OK                     --> Enter
Back                   --> Clear
Rewind                 --> Side button left
Fast forward           --> Side button right
Menu                   --> Side button top
Play/Pause             --> 1
Menu + Rewind          --> Save state
Menu + Fast forward    --> Load state
Menu + Back            --> Quit game
Menu + Play/Pause      --> Pause
```

In the list of games, the D-pad moves, OK starts the game and Back closes the program.
A game can have a map of its own: choose it in the Options of the game, or write "keyboard_hack_file = <file name>" in the section of the game in "jzIntvImGui.ini".
On a Fire TV stick the sound can come late. Smaller audio buffers help: in the General options write "-B1024" and "-C2" in two parameters, starting from the last ones (10 and 9), since the games use the first ones (a parameter of a game replaces the global parameter with the same number).

-------------------
#### Nintendo Switch
- Copy all the content of "bin" folder in the folder "switch/jzIntvImGui" of the SD card (jzIntvImGui.nro, jzIntvImGui.default.ini and the "resources" folder)
- Copy all your roms and bioses in the "resources/Roms" subfolder, or choose your folder in the Options
- Start it from the Homebrew Menu. It's better to open the Homebrew Menu by holding R while starting a game, rather than from the Album: this way the program has all the memory of the console.

In the interface you can use the touch screen (drag the list and the description to scroll them, tap twice a game to start it) or the controllers, as described in "Game controllers". Pressing + and - together in the list closes the program. The text fields of the Options open the keyboard of the console.

During a game, the buttons are the ones of the keyboard hack file chosen in the General options, by default "hackfile_nintendo_switch.cfg" (in "resources/Configs"): all the keypad on the buttons.

```
X+Y (together)     --> 1
X                  --> 2
A+X (together)     --> 3
Y                  --> 4
L3                 --> 5
A                  --> 6
B+Y (together)     --> 7
B                  --> 8
A+B (together)     --> 9
R3                 --> 0
Right Stick Left   --> Clear
Right Stick Right  --> Enter
L or R             --> Side button top
ZL                 --> Side button left
ZR                 --> Side button right
L+ZL (together)    --> Save state
R+ZR (together)    --> Load state
-                  --> Reset
+                  --> Pause
+ + - (together)   --> Quit game
Left Stick         --> Disc (16 directions)
D-pad              --> Disc (8 directions)
```

A second controller plays with the right Intellivision controller, with the same buttons.

A game can also have a map of its own, chosen in the Options of the game: it wins over the General options for that game.

If you wish to have jzIntvImGui, or a single game, in the HOME menu, you can install an NSP forwarder: it starts sdmc:/switch/jzIntvImGui/jzIntvImGui.nro, with the name of a rom as argument for a single game (see "Start a game directly"), and when you quit you go back to the HOME menu. An NSP is not provided, since it must be made with the keys of your own console. For example, nsp-forwarder 0.0.8 or later (https://github.com/TooTallNate/switch-nsp-forwarder) makes one for jzIntvImGui on the console itself, and nton (https://github.com/TooTallNate/nton, option --rom) makes one for a single game.

-------------------------
# Development notes
jzIntvImGui is a CMake project (app/src/main/cpp/CMakeLists.txt, CMake 3.10 or later), the same for Windows, Linux, Android and Nintendo Switch. You can open it with an IDE supporting CMake (for example jetbrains CLion, https://www.jetbrains.com/clion/), or build it from the command line, as shown below.

To start the program you built, use "app/bin" as current folder: it has the "resources" folder and "jzIntvImGui.default.ini". For example, on Linux:

     cd app/bin
     ../../build/linux/jzIntvImGui

-------------------
#### Linux
- Install packages (Debian GNU/Linux)
     ```
     sudo apt-get --assume-yes update
     sudo apt-get --assume-yes install build-essential cmake libsdl2-dev libgl-dev
     ```
- Build
     ```
     cmake -S app/src/main/cpp -B build/linux -DCMAKE_BUILD_TYPE=Release
     cmake --build build/linux -j4
     ```

-------------------
#### Windows
The Windows version is built from Linux, with mingw-w64 (package "mingw-w64" in Debian GNU/Linux) and the toolchain file of the project:

     cmake -S app/src/main/cpp -B build/windows -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=$PWD/app/src/main/cpp/cmake/mingw-w64-x86_64.cmake
     cmake --build build/windows -j4

SDL2 for mingw-w64 is in "app/libs/SDL2-Precompiled", and the runtime of mingw-w64 is linked into the executable.
On Windows, a mingw-w64 toolchain (for example the one of MSYS2) should work the same way, without the toolchain file (not tested).

-------------------
#### Android
Project can be loaded directly by Android Studio, or built from the command line. It needs:
- JDK 17
- Android SDK Platform 36
- NDK 29.0.14206865
- CMake 3.22.1 (from the SDK Manager)

Android Gradle Plugin (9.5) and Gradle (9.6, by the wrapper) are downloaded by the build. From the command line:

     ./gradlew assembleRelease

The apk is app/build/outputs/apk/release/app-release.apk (assembleDebug for the debug version). Both versions are signed with the debug key of your computer (see app/build.gradle).

-------------------
#### Nintendo Switch
The Switch version is built with devkitPro, in its container image devkitpro/devkita64 (https://hub.docker.com/r/devkitpro/devkita64), by the script:

     app/build_switch.sh

It uses podman (docker works with the same command). The result is build/switch/jzIntvImGui.nro.
To send it to the console and read the output of the program, open the Homebrew Menu, press Y (netloader) and use nxlink, one of devkitPro's tools:

     nxlink -a <IP address of the Switch> -p jzIntvImGui/jzIntvImGui.nro -s build/switch/jzIntvImGui.nro

-------------------
# Thanks to:

###### Joe Zbiciak and his jzIntv http://spatula-city.org/~im14u2c/intv/
###### Dear ImGui https://github.com/ocornut/imgui
###### SDL2 https://www.libsdl.org/
###### ImguiFileDialog https://github.com/aiekick/ImGuiFileDialog
###### stb_image https://github.com/nothings/stb
###### devkitPro and switchbrew for the Nintendo Switch tools https://devkitpro.org/
###### Emanuele Zangara for creation of terrific configurations buttons and disc button too emanuele.zangara@yahoo.it
###### Zendocon for support, suggestions and tests https://atariage.com/forums/profile/31886-zendocon/
###### larryvgs for support, suggestions and tests https://atariage.com/forums/profile/79111-larryvgs/
###### All the friends of AtariAge for support, feedback and tests for version 3

-------------------
### ChangeLog:

###### 27/08/2020 1.0.0 - First release: compilation with jzIntv sources jzintv-20200712
###### 24/03/2021 2.0.0 - Improved interface
###### 29/05/2021 2.1.0 - Options screen
###### 05/10/2021 2.2.0 - First android release
###### 05/11/2021 2.2.6 - Stable version (Thanks Zendocon for your tests in intermediate releases)
###### 20/11/2021 2.3.2 - Android usb management + jzIntv fix crash on launching a non JLP game after a JLP game
###### 06/05/2022 2.3.7 - Bugfix for Pause button not working<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- Added external jzIntv management (Windows and Linux only)<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- Decreased minSDk Android version to 22, for Amazon Fire Stick devices<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- Added icon to Windows executable<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;(Thanks larryvgs for motivating me to do everything, and for testing :blush:) 
###### 20/11/2026 3.0.0 - Nintendo Switch version in the main branch, with the same sources and CMake build of the other platforms<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- Embedded jzIntv updated to 20200822, with fixes; save and load state on every platform<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- Overlays of the controller (and, on Android, on the keypad)<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- New game database: about 380 games, 440 rom versions, new images<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- Game controllers in the whole interface<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- A game can be started from the command line (Windows, Linux and Nintendo Switch HOME menu forwarders)<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- Dear ImGui 1.93 (with its own word wrap), SDL2 2.32, Windows 64 bit, Android 16 (target SDK 36)<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- Android: game resumed after the app was closed in background, screens with a camera hole, resources updated with every new version<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- The official ini is "jzIntvImGui.default.ini": an update never overwrites your settings, and adds the new games to your ini<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- Amazon Fire TV: a map for the remote<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- Many bug fixes (crashes, memory errors, save states)
###### 27/11/2026 3.0.1 - Android: a button next to the gear shows or hides the disc, the actions, the keypad and the side buttons in every game (also in the Options)<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- The list of games scrolled with a finger no more chooses a game: a tap chooses it when the finger is lifted (in portrait the game starts a moment later, so you see which one; a finger held on a game only chooses it)<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- Pause: the configuration mode no more resumes a game paused by a button or a combo of the keyboard hack file<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- The screenshot, the box and the overlay of the selected game go round by themselves every 5 seconds with a fade, as on the Intellivision Sprint (option "Show the images in turn")<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- While the game is paused, "PAUSED" is shown at the top of the screen (never in the screenshots)<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- A screenshot taken while the game is paused is saved at once, with the picture on the screen (before, only when the game started again)<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- When a game cannot start, the popup shows what jzIntv says; on Android all its messages are also in "jzintv.log"<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- Full screen on Windows and Linux: the one of the desktop (the screen mode never changes), on the screen of the program<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- The games you already had get the images and the description of the new database where theirs are empty<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- The flash memory of a JLP game is saved also when its .cfg asks for it<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- Options: the General and Game tabs say to which games their options apply, and the tabs (also the ones of the images) are bigger and apart as far as the space allows, the selected one in a colour of its own<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- Options: a "?" button next to the box of the JLP, to the fields of the images and to the description explains them; a popup opened in the Options shows at once, over them<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- Android: the maps and palettes replaced by an update are listed, and the old files are kept as ".bak"<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- The files of the Intellivision Sprint next to the ROMs (description, screenshot, box, overlay) are imported where a game has nothing, asking once ("Sprint files..." button in the General options)<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- Options: Back, B and Start of a game controller (Back and Menu of the remote of a Fire TV stick) close them without saving; the Menu button of the remote opens them also when the remote reaches the program as a keyboard (before, only as a game controller)<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- Android: after a touch nothing stays highlighted (before, the last item touched kept the colour of an item under the mouse, and a tab could look chosen)<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- With a finger, a popup or the list of a combo no more scrolls the window under it (the list of games, the Options)<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- L of a game controller (and Shift+Tab) goes to the previous tab, R (and Tab) to the next one (before, both L and R went to the next one)<br>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;- Nintendo Switch: the Options scroll with a finger too (before, only with their scrollbar)
###### 29/11/2026 3.0.2 - Options: a "?" next to "Keyboard hack file" explains the keyboard hack files, with a link to a guide on how to write one
<br/><br/>
Have fun! <br/>
###### Daniele Moglia (jenergy@tiscali.it)
