# Scoreboard

An LED scoreboard with three buttons on top. It knows the rules of 35 sports and games, from table
tennis to a chess clock. The case, the button board and the firmware are in this repository.

**Play with it in the browser: <https://juano2310.github.io/scoreboard/>**
The display on that page runs this firmware's own rules, built for the browser.

![The web site: the scoreboard in 3D, its display running the firmware](docs/img/site.png)

By [Risso Design](https://rissodesign.com/).

## Where it stands

| Part | State |
|---|---|
| Rules core, 35 sports | Written, and its rule checks pass on a PC |
| Firmware for the ESP32-S3 | Compiles (arduino-esp32 3.3.13) and is released by GitHub Actions. Runs on the driver board and lights the LED panel (December 2026). **The wired buttons are not yet tested** |
| App (Flutter) | Written: live display, the three buttons, sports, settings and firmware updates over Bluetooth. **Not yet tried on the board** |
| Wireless buttons | Work: an ESP32-C6 with Zigbee and two Sonoff SNZB-01P buttons score on the board, also after a restart (January 2027). It needs [two resistors](#the-two-resistors). **Not yet tried: a third button for the bar, and a night switched off** |
| Screen savers | Written, and tested on a PC. **Not yet tried on the board, and neither is its Wi-Fi** |
| Web site | Built. A 3D scoreboard made from the CAD parts, its display lit by the rules core running as WebAssembly |
| Case | Modelled and checked for collisions in CAD, both ways up. A first body was printed in December 2026: its square side ribs sagged, so the ribs now have 45 degree sides. **The new body is not yet printed** |
| Button board | Laid out, DRC clean. First boards ordered in December 2026, black mask. Those need [two resistors](#the-two-resistors) added by hand, version 4 has a place for them. **Not yet tested** |
| Sound | The core decides when to beep. The driver board's codec is not wired up yet |

Two fits are not modelled and need a look on the real parts before the back goes on: the height of the
USB-C ribbon's plug on the driver board (about 22 mm of room behind the board), and the ribbon's reach
from the socket to the driver board (20 cm should cover it).

## How it is played

| Button | Press | Two quick presses | Hold |
|---|---|---|---|
| Left, right | Scores for that side | Takes a point off that side | Takes the last score back, whoever scored (16 steps) |
| Bar | Starts and stops the clock. In baseball, an out | Starts the [screen saver](#the-screen-saver) | Opens the menu |

A point counts a third of a second after the press, in case a second press follows. Until then the score of that
side is darker. The bar does not wait: if a second press follows, what the first one did is taken back, so a clock
that ran runs on. For two real points, or two outs, leave a little more time between the presses.

In the menu the side buttons move, the bar chooses, and holding the bar leaves. The menu has: next
half or quarter, game, sport, the sport's own options (points, best of, minutes), swap sides, colours
(12 pairs), brightness and the screen saver. The game is saved two seconds after every change, so a
power cut does not lose the score.

GAME in the menu opens two choices: **START NEW** starts again from zero, and **COIN TOSS** spins a coin
with a face for each team. Before the first point the winner also gets the serve, in the sports that
have one.

Sports where a score can be worth more than one (basketball, rugby, American football) open a
chooser: the first press shows the most common value, each further press the next one, and the
score counts after a second and a half without a press. There two quick presses choose the next value, so
hold to take a score back.

![Six moments on the display: table tennis, tennis, soccer, basketball, a chess clock and baseball](docs/img/display.png)

## The screen saver

After five minutes without a press the display starts to play by itself, or goes dark if you prefer. It never does while a clock runs,
and an unfinished game stays for an hour. Two quick presses of the bar start it at once, in the middle of a game too.
Any button brings the game back, score and all, and that
press does nothing else. That goes for the three on the scoreboard and for the wireless ones.

![Nine screen savers: balls, Pong, fireworks, fish, the game of life, stars, the clock, and the weather twice](docs/img/savers.png)

| Saver | What it shows |
|---|---|
| Mix | All of them in turn, 40 seconds each, with the clock and the weather in between. This is the one a new scoreboard has |
| Balls | A basketball, a soccer ball and a tennis ball that bounce and bump into each other |
| Pong | Plays against itself in the colours of the two teams. The score is the time, once that is known |
| Fireworks, Fish, Life, Stars | Rockets, an aquarium, Conway's game of life, a flight through the stars |
| Clock | The time and the date |
| Weather | The weather now, the temperature, and the highest and lowest of the day |
| Screen off | Nothing: every lamp is off until the next press |
| None | The game stays on the display, and two quick presses of the bar are two presses |

Choose one in the menu under SAVER, or in the app. The app also sets how long it waits (1, 5, 10 or 30 minutes),
12 or 24 hours, and Fahrenheit or Celsius.

**The clock and the weather need Wi-Fi**, the others do not. In the app, open Settings > Wi-Fi and place, choose
your network, type in its password, and look for your town. The scoreboard itself looks for the networks, so the
list has the ones it can use, all 2.4 GHz. A hidden one can be typed in. Every half hour the scoreboard joins
the network for a few seconds, asks [Open-Meteo](https://open-meteo.com/) for both, and switches Wi-Fi off again.
Only the place is sent there, rounded to about a kilometre. The password goes from the app to the scoreboard over the paired
Bluetooth link and is stored on the board, not encrypted; nothing reads it back. Weather older than three hours is
not shown.

## The sports

| Group | Sports |
|---|---|
| Racket and net | Table tennis, badminton, pickleball, volleyball, beach volleyball, squash, racquetball, tennis, padel |
| Goals and clocks | Soccer, futsal, basketball, 3x3 basketball, handball, ice hockey, field hockey, water polo, rugby, American football, lacrosse, netball, ultimate |
| Bat and ball | Baseball, softball, kickball |
| Bar and yard | Foosball, air hockey, cornhole, bocce, pool, darts |
| Table and clock | Chess clock, first to, counter, countdown |

Every sport is one entry in [`firmware/scoreboard/src/core/sb_sports.h`](firmware/scoreboard/src/core/sb_sports.h):
its name, which set of rules it uses, its numbers and its menu options. Add an entry and it appears
on the device and on the web site. There are six sets of rules: rally sports with sets and serve,
tennis, sports with a game clock, the chess clock, baseball, and a plain countdown.

## What is in here

| Folder | What |
|---|---|
| `app` | The phone and web app, in Flutter |
| `firmware/scoreboard` | The Arduino sketch. `src/core` is the rules, the menu and the 64 x 32 picture, with no hardware in it. `ble.cpp` is the link to the app, `net.cpp` gets the time and the weather |
| `firmware/zigbee` | The sketch for the optional Zigbee board, an ESP32-C6 SuperMini |
| `firmware/test` | The tests of the rules, the messages to the app and the Zigbee board. `sh firmware/test/run.sh` |
| `firmware/tools` | Builds the core as WebAssembly, makes the fonts, turns test pictures into PNG |
| `hardware/case` | The case: CadQuery model, print files, collision checks, line drawings |
| `hardware/button_board` | The button board: KiCad project, Gerbers, BOM, placement file |
| `site` | The web site, as GitHub Pages serves it |
| `tools/build_site.py` | Puts `site/index.html` together from the tests, the firmware table and the CAD drawings |
| `tools/pack_firmware.py` | Turns a firmware build into the files of a release |
| `.github/workflows` | `release.yml` tests, builds and releases the firmware; `pages.yml` publishes the site with the latest release and the web app; `app.yml` tests the app and builds the Android APK |

## Parts

| Qty | Part | Notes |
|---|---|---|
| 1 | Waveshare RGB-Matrix-P4-64x32 | 256 x 128 mm LED panel, 4 mm pitch. Keep the 4-pin power cable from its box |
| 1 | Waveshare ESP32-S3-RGB-Matrix | Driver board, plugs onto the panel's input connector. Keep the two short M3 screws from its box, for the power cable |
| 1 | Button board | `hardware/button_board/fab/gerbers_scoreboard_buttons.zip`, 2 layers, **1.0 mm thick** |
| 1 | PCA9536D or PCA9536DR, SOIC-8 | U1 on the button board, reads the switches. Not the smaller PCA9536DGK or DP |
| 1 | Capacitor, 100 nF, 0805 | C1 on the button board |
| 2 | Resistor, 2.2 kΩ, 0805 | R1 and R2 on the button board, from version 4. On an older one, two with wire legs instead, see [The two resistors](#the-two-resistors) |
| 4 | Tactile switch, 12 x 12 x 7.3 mm | Soldered to the button board |
| 1 | 4-pin right-angle pin header, 2.54 mm pitch | On the button board, for the driver board. Two more for the ESP32-C6, one at each end of its wires |
| 1 | Cable: SH1.0 4-pin plug to four 2.54 mm sockets, 200 mm | From the driver board's GPIO connector to the button board. Sold as Qwiic or STEMMA QT to female jumper wires |
| 1 | USB-C ribbon extension, 20 cm | 90-degree plug to female "Type-C 3.1 Through" socket. The one in Tap Deck and Open Clock |
| 1 | USB-C cable or adapter, angled "up / down" | Its cable leaves across the flat side of the plug. Head up to 14 mm wide, standing out 9 mm or less |
| 8 | M3 x 10 flat-head screw | Back plate, into the plastic |
| 7 | M3 x 6 button-head screw | 6 button pins, 1 socket clamp |
| 6 | M3 washer, 7 mm across, 0.5 mm thick | Under the button pin screws |
| 1 | 1/4"-20 heat-set insert | Tripod thread, 8.0 mm hole |
| 1 | ESP32-C6 SuperMini | Optional, for wireless buttons. Also two more of the pin headers, four female to female jumper wires, 200 mm, and two cable ties, 2.5 mm wide. See [Wireless buttons](#wireless-buttons) |
| 4 | Clear silicone push-in "tusk" feet, 5 mm size | 8.5 mm head, 3 mm thick, 7.5 mm barbed stem. The ones on the screw dispenser and Tap Deck |

## The case

![The back, with the cable groove down and with the plate turned so it points up](docs/img/back.png)

The USB-C socket faces out of the back, long side level, and sits at the floor of a groove 9.5 mm deep
that runs to the edge. The groove is 16 mm wide around the plug and 11 mm where the cable leaves. A plug
of the "up / down" angled kind sits inside it, so the case hangs flat on a wall. The back plate fits both
ways up: turned, the groove points up and the buttons stay on top. Each way has its own pair of keyholes,
100 mm apart.

The socket slides in a tunnel and an M3 x 6 screw clamps it. One up to about 13 mm long goes all
the way back, flush with the floor of the groove. A longer one sits further out.

`hardware/case/out/3mf` has a Bambu Studio project for each plate, for the Bambu Lab H2D. Open one, pick your
filament, slice and print. The parts lie as they should be printed, without supports.

| File in `hardware/case/out/3mf` | What | Estimate |
|---|---|---|
| `scoreboard-test-back-plate.3mf` | Small pieces to try the USB socket, the ESP32-C6 and a wall screw first | 33 min, 13 g |
| `scoreboard-test-body.3mf` | Small pieces to try the switch, the tripod insert, and the side ribs with two feet first | 1 h 10 min, 38 g |
| `scoreboard-body.3mf` | Body, front face down, 264.8 x 147.8 x 43 mm | 3 h 45 min, 181 g |
| `scoreboard-back-plate.3mf` | Back plate, outside face down. With a pocket for the optional ESP32-C6 | 4 h 5 min, 181 g |
| `scoreboard-round-buttons.3mf` | Both round buttons, top face down | 22 min, 6 g |
| `scoreboard-bar.3mf` | Bar, top face down | 23 min, 9 g |

They use Bambu's stock H2D presets with four wall loops, which makes the screw posts solid. The back plate
prints its first layer with one wall, without gap fill and at 50 mm/s: with the stock settings the nozzle runs
empty between the dots of the grille, and the first layer starts with a hole in one corner. For another
printer, the same parts are in `hardware/case/out` as STL files, and `scoreboard_assembly.step` is the whole
thing for CAD.

The side ribs run parallel to the layers, so their grooves have 45 degree sides and print without
sagging. The four holes for the feet are 5.0 mm through a 3 mm base, as on Tap Deck,
where they hold well. The ribs and feet test piece has holes from 4.4 to 5.0 mm: if 5.0 is loose on your
printer, put the size that holds best in `FOOT_HOLE`.

Every number is at the top of `scoreboard_case.py`. `python3 scoreboard_case.py` rebuilds the files
and `python3 check_case.py` checks that no two parts collide, with the back plate both ways up, and
that the LED panel can still slide in.

![The parts, taken apart](docs/img/exploded.png)

## The button board

The driver board has two free pins, GPIO45 and GPIO46, on a 4-pin connector. The four switches
(one under each round button, two under the bar) solder to a 243 x 21.2 mm board under the top
wall. A PCA9536 on it reads them over I2C at address 0x41.

The board is also the splitter for that connector. It has two 4-pin headers on the same four lines: J1 for
the cable from the driver board and J2 for the optional ESP32-C6. They lie flat under the board and face
left and right, so ordinary 2.54 mm sockets fit above the LED panel.

![How the buttons, the switches and the board fit in the top wall](docs/img/button-assembly.png)

Order it 1.0 mm thick: with a 1.6 mm board the screws under it hang into the path the LED panel
slides through. `sh hardware/button_board/generator/build.sh` rebuilds the schematic, the board and the Gerber
files, and stops if a design rule or a connection is wrong.

### The two resistors

The driver board pulls GPIO45 and GPIO46 to ground with 10 kΩ each (R59 and R60 in
[Waveshare's schematic](https://github.com/waveshareteam/ESP32-S3-RGB-Matrix/tree/main/hardware/schematics)).
The ESP32's own pull-ups are too weak against that, so both wires stay low and no board on them is heard.
Two resistors of 2.2 kΩ win against that, and 1.5 to 2.7 kΩ also works. **Button board version 4 has a place
for them, R1 and R2.** The version is printed on its underside. On an older one, or without a button board, add
them by hand with the power off:

| From | To |
|---|---|
| SCL (GPIO45, pin 19 of the ESP32-C6) | 3V3 |
| SDA (GPIO46, pin 20 of the ESP32-C6) | 3V3 |

One pair serves both boards. Solder it to the header pins of the ESP32-C6, or to those of J1 or J2 if
there is no ESP32-C6. A pair on both does no harm. 2.2 kΩ on the ESP32-C6 is tried and works.

**To flash the driver board over USB, unplug its 4-pin cable first.** GPIO46 has to be low for it to go into
flashing mode, and the resistor holds it high. Updates from the app work with the cable in.

## Assembly

1. Press the tripod insert into the hole in the base.
2. Solder the small parts under the button board, unless it came with them: U1 with pin 1 at the triangle,
   C1, R1 and R2. Then solder the pin headers there, bodies flat against the board and pins pointing
   outwards, and cut any end that stands out more than 3 mm on the top side. Plug the driver board's
   cable onto J1. Hold the board flat under the top wall, push the four switches in from above and solder
   their legs from inside.
   On a board older than version 4 and without an ESP32-C6, also solder
   [the two resistors](#the-two-resistors) to the pins of J1 or J2.
3. Drop in the two round buttons and the bar. Fix each guide pin from inside with a washer and an
   M3 x 6 screw.
4. Take the four magnetic feet off the panel's corners, then put the driver board on the panel's
   input connector.
5. **Connect the panel's power cable, with USB unplugged.** Push the plug into the VCC / GND socket in
   the middle of the panel's back. Screw the red wires to the driver board's **5V** post and the black
   wires to its **GND** post. Check that 5V goes to VCC and GND to GND: the wrong way round can
   destroy the panel.
6. Slide the panel in from behind. Plug the button board's cable into the driver board's GPIO connector.
7. Push the USB-C socket into the tunnel in the back plate from inside, long side level, and
   tighten the M3 x 6 screw in the top of the holder. Plug the ribbon into the driver board. Either
   USB-C port powers it, the one marked USB also takes new firmware.
8. Close the back with eight M3 x 10 screws, groove down or groove up.
9. Push the four feet into the holes in the base from underneath until the heads sit flat. Their barbs
   catch behind the 3 mm base.

**Wrong or dim colours?** The power cable of step 5 is missing or loose. Without it the panel still
glows, on the little power that reaches it through the data pins.

## Wireless buttons

Optional: an ESP32-C6 SuperMini lets Zigbee buttons keep score, up to six of them. The scoreboard is
the whole Zigbee network, so no hub and no Wi-Fi is needed.

![The driver board on header J1 of the button board, the ESP32-C6 on header J2](docs/img/zigbee-wiring.png)

| Driver board, GPIO connector | Button board, J1 and J2 | ESP32-C6 SuperMini |
|---|---|---|
| IO45 | SCL | 19 |
| IO46 | SDA | 20 |
| 3V3 | 3V3 | 3V3 |
| GND | GND | GND |

1. **Put the firmware on the ESP32-C6 first, over USB, before it is wired up.** The installer on the web
   site finds out which of the two boards is plugged in. From then on leave its USB empty while it is
   connected to the scoreboard: both would feed its 3.3 V.
2. Solder a right-angle header to the pins 19, 20, 3V3 and GND of the ESP32-C6, on the side without parts,
   with its pins pointing outwards. Unless your button board is version 4 with R1 and R2 on it,
   solder a 2.2 kΩ resistor from pin 19 to 3V3 and another from pin 20 to 3V3. Without
   [these two](#the-two-resistors) the scoreboard does not hear the board, and the menu has no ADD BUTTON.
   With the power off, connect it to header J2 of the button board with four jumper wires. All three boards have the four in the same order, so no wires cross.
3. Check the driver board's cable on J1. Go by the printed names: a ready-made SH1.0 cable has its colors
   in another order than this connector, and swapping 3V3 and GND can destroy all three boards. IO45 and
   IO46 may be swapped: when nothing answers, the firmware tries them the other way round. J1 and J2
   are the same four lines, so either board works on either header. Without the button board, the four
   wires can go straight from the driver board to the ESP32-C6. Button board v2 has no headers: solder the
   ESP32-C6 to its four spare pads.
4. Strap it into the back plate, as below.
5. On the scoreboard, hold the bar for the menu and choose ADD BUTTON. Choose LEFT, BAR or RIGHT with the side
   buttons and press the bar. The display counts down from 60, and the bar stops it. The app can also let a button in.
6. Hold the reset button of the Zigbee button for 5 seconds until its light flashes. On a Sonoff SNZB-01
   it is under the back cover. The display says which button it is now.
   To give a button that was added before another part, choose the part the same way and then just press it.

![The pocket on the inside of the back plate, and which of the two to use](docs/img/zigbee-pocket.png)

**The pocket.** The back plate has two on the inside, one for each way up. Use the one below the driver
board: it is open at the top.

1. Lay a 2.5 mm cable tie into the slots of both walls, flat against the plate, ends up.
2. Slide the ESP32-C6 in from above, USB up, components towards the plate. Boards from 22.5 to 27 mm long
   and 18 mm wide fit, and small ribs hold them.
3. Close the tie around the board, snug and not hard. It locks the board, whichever way the case is turned.
4. Plug in the wires and tie them to the bar above the plugs, so a pull does not reach the plugs. With
   200 mm wires the plate can be opened and laid down. Lead them to J2 over the rib next to it.

`scoreboard-test-back-plate.3mf` tries your board before the whole plate is printed.

The menu offers the first part that is still free: left, then right, then the bar. Buttons the app lets in get
theirs in that order. The app also changes the part, shows the batteries and removes buttons.

| On the Zigbee button | On the scoreboard |
|---|---|
| One press | The same press. It counts about half a second later: a Sonoff button waits to see if a second one follows. **When the game is over, a press of any wireless button starts a new one** |
| Two quick presses | The same two: takes a point off that side, or starts the screen saver |
| Long press, about 2 seconds | **Left, right: starts a new game, at any moment.** Bar: opens the menu |

Holding left or right on the scoreboard itself, or in the app, still takes the last score back. It also brings back a
game that a wireless button ended by mistake, with its clock. In the first second after the end one press does not start a
new game: a press from just before the end arrives after it.

**A button that does nothing** has most likely lost the ESP32-C6. That happens when it is pressed while the
scoreboard is off, or when the scoreboard is switched off within two minutes after the button joined or came back. It is still
paired: leave the scoreboard on and it comes back by itself. Until then its presses are not sent, and pressing
it more does not help. Measured on a Sonoff SNZB-01P: it searches for a minute, pauses for one, searches for
another, and then pauses for five. Whether later pauses are longer is not known.

The light on the ESP32-C6 is red without a network, blinks blue while a button can join, and flashes white
for a press. Its BOOT button also lets a button in. Holding BOOT for ten seconds forgets every button.
Without a Zigbee button the wires can be tried over USB, with the 3V3 wire off: send `l`, `b` or `r` for a
press and `L`, `B` or `R` for a hold. `?` lists the buttons and says why the board last started.

To build it in the Arduino IDE: board "ESP32C6 Dev Module", USB CDC On Boot: Enabled, Flash Size: 4MB,
Zigbee Mode: Zigbee ZCZR (coordinator/router), Partition Scheme: Zigbee ZCZR 4MB with spiffs.
It needs version 3.3.13 or newer of the esp32 boards package: with an older one the scoreboard never hears the board.

## Firmware

Arduino IDE: open `firmware/scoreboard`, choose the board "ESP32S3 Dev Module" (USB CDC On Boot:
Enabled, PSRAM: OPI PSRAM, Flash Size: 16MB, Partition Scheme: 16M Flash (3MB APP/9.9MB FATFS)) and
install the libraries "ESP32 HUB75 LED MATRIX PANEL DMA Display" and "NimBLE-Arduino".
The web site installs the latest release over USB from Chrome or Edge. Unplug the 4-pin cable of the GPIO
connector first, see [The two resistors](#the-two-resistors).

Without the button board you can still try it: send `l`, `b` or `r` over serial for a press, and
`L`, `B` or `R` for a hold.

The rules are tested on a PC:

```
sh firmware/test/run.sh
```

## The app

`app/` is one Flutter app for Android, iOS and the browser: <https://juano2310.github.io/scoreboard/app/>.
It talks to the scoreboard over Bluetooth, so neither needs a network, except to download new firmware and for
the [clock and the weather](#the-screen-saver).

| Screen | What it does |
|---|---|
| Remote | Shows the display lamp by lamp, with the three buttons under it. Tap to score, hold to undo. Each button says what it does at that moment. CHANGE, beside the sport, goes to another one |
| Sports | Every sport as a drawing of its court, table or dial, with what was played lately on top. A tap picks one and shows its rules, and START puts it on the scoreboard. The list comes from the scoreboard, so new firmware brings new sports without a new app. Until [`court.dart`](app/lib/widgets/court.dart) has a drawing for it, a new one gets the mark of the scoreboard |
| Settings | The sport and its options, swap sides, end the period, new game, brightness and colours, the screen saver with its Wi-Fi, and the wireless buttons |
| Firmware | Installs the latest release over Bluetooth |

The first time a phone connects, the scoreboard shows six digits to type in. One phone can be connected
at a time.

**The first install is over USB.** Release 0.1.0 has no Bluetooth, so put 0.1.1 or newer on the board
from the web site once. After that the app does it. An update goes into the second half of the flash and
is checked before it counts: if the new firmware does not run for 15 seconds, the old one comes back at
the next start. The score is kept.

Browsers with Bluetooth are Chrome and Edge, on a computer or on Android. iPhones have none, so there the
app has to be installed. To run it from the source, once per computer:

```
cd app
flutter create --platforms=android,ios,web --org com.rissodesign --project-name scoreboard .
dart run tool/setup_platforms.dart
flutter run
```

`flutter test` checks the app against messages and pictures the firmware itself wrote:
`firmware/test/run.sh` builds `/tmp/sb_test` and `/tmp/saver_test`, and both write them again with
`--app app/test/samples` after a change to `sb_link.cpp` or `sb_pack`. The messages are described at the top of
`firmware/scoreboard/ble.cpp`.

## Releases

Every change to `firmware/scoreboard` or `firmware/zigbee` that reaches `main` becomes a release, made by
`.github/workflows/release.yml`: the tests run, both firmwares are built, and the release
gets `scoreboard-full.bin` and `scoreboard-zigbee-full.bin` (for USB), `scoreboard-app.bin`, `manifest.json`,
`SHA256SUMS.txt`, the print files of the case and the Gerbers of the button board. The version
counts up by itself from the last tag, starting at 0.1.0. To choose one, run the workflow by hand
(Actions > Release > Run workflow) with a version.

After a release the Pages workflow puts the firmware beside the web site, where the installer on
the site and the app take it from. A pull request that touches the firmware is tested and built, but not
released.

One-time setup: Settings > Pages > Build and deployment > Source: GitHub Actions.

## The web site

`site/` is the page as GitHub Pages serves it. The board on it is the CAD model
(`hardware/case/web_meshes.py` writes `site/models`), the display is the firmware's own picture,
and the camera follows the scroll: front, buttons, back, the back plate turning, and the parts
taken apart. Where WebGL 2 is missing or reduced motion is asked for, the same sections show line
drawings from the CAD model instead. Add `?flat` to the address to see that version.

![The parts move apart as the page scrolls](docs/img/site-open.png)

`python3 tools/build_site.py` rebuilds `site/index.html`: it runs the tests, builds the
WebAssembly, reads the sports out of it and draws the hairline figures. The 3D library is bundled
once with `npm i three@0.170.0 esbuild` and
`npx esbuild site/vendor/three.entry.js --bundle --format=esm --minify --outfile=site/vendor/three.js`.

## Credits

The 3D view uses [three.js](https://threejs.org/) (MIT).

The weather is from [Open-Meteo](https://open-meteo.com/) (CC BY 4.0, free for non-commercial use), and the list of
towns comes from there too, made from GeoNames.

The display fonts are the public-domain X11 "misc-fixed" 5x7 and 4x6. The site is set in Archivo
and JetBrains Mono (SIL Open Font License, `site/fonts/OFL.txt`). The installer on the site is
[ESP Web Tools](https://esphome.github.io/esp-web-tools/).
