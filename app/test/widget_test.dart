import 'dart:async';
import 'dart:io';

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:scoreboard/app.dart';
import 'package:scoreboard/board_controller.dart';
import 'package:scoreboard/screens/settings_screen.dart';
import 'package:scoreboard/screens/sports_screen.dart';
import 'package:scoreboard/services/board_ble.dart';
import 'package:scoreboard/theme/rd_theme.dart';
import 'package:scoreboard/widgets/rd_widgets.dart';
import 'package:shared_preferences/shared_preferences.dart';

import 'fake_board.dart';
import 'firmware_test.dart' show site;
import 'place_search_test.dart' show atlas;

Future<BoardController> open(WidgetTester tester, FakeRadio radio, {Size size = const Size(400, 860)}) async {
  SharedPreferences.setMockInitialValues(<String, Object>{});
  tester.view.physicalSize = size;
  tester.view.devicePixelRatio = 1;
  addTearDown(tester.view.reset);
  final BoardController controller = BoardController(
    radio: radio,
    feed: site(),
    places: atlas(),
    restartTime: const Duration(milliseconds: 50),
  );
  addTearDown(controller.dispose);
  await tester.pumpWidget(ScoreboardApp(controller: controller));
  return controller;
}

/// The fonts of the app. The one the tests have otherwise is about twice as wide.
Future<void> loadFonts() async {
  for (final MapEntry<String, List<String>> family in const <String, List<String>>{
    RdText.sans: <String>['Archivo-Regular', 'Archivo-Medium', 'Archivo-SemiBold'],
    RdText.expanded: <String>['ArchivoExpanded-Regular', 'ArchivoExpanded-Medium', 'ArchivoExpanded-Bold'],
    RdText.monoFamily: <String>['JetBrainsMono-Regular', 'JetBrainsMono-Medium'],
  }.entries) {
    final FontLoader loader = FontLoader(family.key);
    for (final String file in family.value) {
      loader.addFont(Future<ByteData>.value(ByteData.sublistView(File('assets/fonts/$file.ttf').readAsBytesSync())));
    }
    await loader.load();
  }
}

/// Lets everything that was started come to its end. The end of a subscription is announced outside the
/// clock of the test, so the test has to step out of it for a moment: pumping alone would wait forever.
Future<void> settle(WidgetTester tester) async {
  for (int i = 0; i < 20; i++) {
    await tester.runAsync(() => Future<void>.delayed(Duration.zero));
    await tester.pumpAndSettle();
  }
}

Future<void> link(WidgetTester tester) async {
  await tester.tap(find.text('FIND MY SCOREBOARD'));
  await settle(tester);
  await tester.ensureVisible(find.text('Scoreboard'));
  await settle(tester);
  await tester.tap(find.text('Scoreboard'));
  await settle(tester);
}

void main() {
  testWidgets('finds the scoreboard, connects and shows its game', (WidgetTester tester) async {
    final FakeBoard board = FakeBoard();
    final BoardController controller = await open(tester, FakeRadio(<FakeBoard>[board]));
    await link(tester);
    expect(controller.state, LinkState.linked);
    expect(board.commands, <String>['R', 'P']);
    expect(controller.picture.value, isNotNull);
    expect(find.text('Basketball'), findsOneWidget);
    expect(find.text('Score'), findsNWidgets(2));
    expect(find.text('Stop'), findsOneWidget);
  });

  testWidgets('a press and a hold reach the scoreboard, and the buttons follow the game', (WidgetTester tester) async {
    final FakeBoard board = FakeBoard();
    await open(tester, FakeRadio(<FakeBoard>[board]));
    await link(tester);
    board.commands.clear();
    await tester.tap(find.byKey(const ValueKey<String>('left')));
    await tester.tap(find.byKey(const ValueKey<String>('bar')));
    await settle(tester);
    await tester.longPress(find.byKey(const ValueKey<String>('right')));
    await settle(tester);
    expect(board.commands, <String>['T 0', 'T 1', 'H 2']);
    board.change(<String, Object?>{
      'keys': <String>['Score', 'Start', 'Score'],
    });
    await settle(tester);
    expect(find.text('Start'), findsOneWidget);
  });

  testWidgets('works lying down and on a large screen', (WidgetTester tester) async {
    for (final Size size in const <Size>[Size(860, 400), Size(1280, 800), Size(340, 600)]) {
      final FakeBoard board = FakeBoard();
      final BoardController controller = await open(tester, FakeRadio(<FakeBoard>[board]), size: size);
      await link(tester);
      expect(find.byKey(const ValueKey<String>('bar')), findsOneWidget);
      unawaited(controller.disconnect());
      await settle(tester);
      expect(controller.state, LinkState.off);
      await tester.pumpWidget(const SizedBox());
    }
  });

  testWidgets('asks before a running game is thrown away', (WidgetTester tester) async {
    final FakeBoard board = FakeBoard();
    await open(tester, FakeRadio(<FakeBoard>[board]));
    await link(tester);
    board.commands.clear();
    await tester.tap(find.byKey(const ValueKey<String>('sport')));
    await settle(tester);
    await tester.ensureVisible(find.text('Badminton'));
    await settle(tester);
    expect(find.textContaining('This ends the game'), findsNothing);
    await tester.tap(find.text('Badminton'));
    await settle(tester);
    expect(find.text('This ends the game and its score.'), findsOneWidget);
    expect(find.textContaining('Rally scoring to 21'), findsOneWidget);
    expect(board.commands, isEmpty); // a tap only picks it
    await tester.tap(find.text('START BADMINTON'));
    await settle(tester);
    expect(board.commands, <String>['S 1']);
    expect(find.byKey(const ValueKey<String>('bar')), findsOneWidget);
  });

  testWidgets('warns of nothing when there is no score to lose', (WidgetTester tester) async {
    final FakeBoard board = FakeBoard();
    board.state = <String, Object?>{...board.state, 'live': 0};
    await open(tester, FakeRadio(<FakeBoard>[board]));
    await link(tester);
    await tester.tap(find.text('CHANGE'));
    await settle(tester);
    await tester.tap(find.text('Badminton'));
    await settle(tester);
    expect(find.text('START BADMINTON'), findsOneWidget);
    expect(find.textContaining('This ends the game'), findsNothing);
  });

  testWidgets('every sport can be picked, on every size of screen', (WidgetTester tester) async {
    await tester.runAsync(loadFonts);
    for (final Size size in const <Size>[Size(320, 568), Size(400, 860), Size(860, 400), Size(1280, 800)]) {
      final FakeBoard board = FakeBoard();
      final BoardController controller = await open(tester, FakeRadio(<FakeBoard>[board]), size: size);
      await link(tester);
      await tester.tap(find.byKey(const ValueKey<String>('sport')));
      await settle(tester);
      expect(controller.sports.length, greaterThan(30));
      for (final Sport sport in controller.sports) {
        final Finder tile = find.byWidgetPredicate((Widget w) => w is SportTile && w.sport.index == sport.index);
        await tester.ensureVisible(tile);
        await tester.pumpAndSettle();
        await tester.tap(tile);
        await tester.pumpAndSettle();
        expect(tester.widget<SportTile>(tile).picked, isTrue, reason: '${sport.name} at $size');
        expect(tester.widget<SportStage>(find.byType(SportStage)).sport.name, sport.name);
        // what opened did not cover it
        final Rect at = tester.getRect(tile);
        final Rect stage = tester.getRect(find.byType(SportStage));
        expect(at.overlaps(stage), isFalse, reason: '${sport.name} at $size: $at, covered by $stage');
      }
      unawaited(controller.disconnect());
      await settle(tester);
      await tester.pumpWidget(const SizedBox());
    }
  });

  testWidgets('very large letters fit: the rules then scroll', (WidgetTester tester) async {
    await tester.runAsync(loadFonts);
    await open(tester, FakeRadio(<FakeBoard>[FakeBoard()]), size: const Size(360, 640));
    await link(tester);
    tester.platformDispatcher.textScaleFactorTestValue = 2;
    addTearDown(tester.platformDispatcher.clearTextScaleFactorTestValue);
    await settle(tester);
    await tester.tap(find.byKey(const ValueKey<String>('sport')));
    await settle(tester);
    await tester.ensureVisible(find.text('Rugby'));
    await tester.tap(find.text('Rugby'));
    await settle(tester);
    expect(tester.getRect(find.text('START RUGBY')).bottom, lessThan(640));
  });

  testWidgets('the tabs go to their group and follow the page', (WidgetTester tester) async {
    await open(tester, FakeRadio(<FakeBoard>[FakeBoard()]));
    await link(tester);
    await tester.tap(find.byKey(const ValueKey<String>('sport')));
    await settle(tester);
    Color tab(String name) => tester.widget<RdLabel>(find.widgetWithText(RdLabel, name).first).color;
    expect(tab('RACKET AND NET'), RdColors.text);
    await tester.tap(find.text('GOALS AND CLOCKS').first);
    await settle(tester);
    expect(tab('GOALS AND CLOCKS'), RdColors.text);
    expect(tab('RACKET AND NET'), RdColors.muted);
    expect(tester.getTopLeft(find.text('Soccer')).dy, inInclusiveRange(100, 400));
    await tester.fling(find.text('Soccer'), const Offset(0, 900), 3000);
    await settle(tester);
    expect(tab('RACKET AND NET'), RdColors.text);
  });

  testWidgets('offers again what was played before, chosen here or on the scoreboard', (WidgetTester tester) async {
    final FakeBoard board = FakeBoard();
    final BoardController controller = await open(tester, FakeRadio(<FakeBoard>[board]));
    await link(tester);
    expect(controller.playedLately, isEmpty); // only what is on now
    board.change(<String, Object?>{'sport': 7});
    await settle(tester);
    board.change(<String, Object?>{'sport': 30});
    await settle(tester);
    expect(<String>[for (final Sport s in controller.playedLately) s.name], <String>['Tennis', 'Basketball']);
    expect((await SharedPreferences.getInstance()).getStringList('sports.played'), <String>['Darts', 'Tennis', 'Basketball']);
    await tester.tap(find.byKey(const ValueKey<String>('sport')));
    await settle(tester);
    expect(find.text('PLAYED LATELY'), findsOneWidget);
    board.commands.clear();
    await tester.tap(find.text('Tennis').first);
    await settle(tester);
    await tester.tap(find.text('START TENNIS'));
    await settle(tester);
    expect(board.commands, <String>['S 7']);
  });

  testWidgets('the sport can be changed from the settings too', (WidgetTester tester) async {
    await open(tester, FakeRadio(<FakeBoard>[FakeBoard()]));
    await link(tester);
    await tester.tap(find.text('SETTINGS'));
    await settle(tester);
    await tester.tap(find.text('CHANGE'));
    await settle(tester);
    expect(find.text('What are you playing?'), findsOneWidget);
  });

  testWidgets('shows every colour set on a narrow phone', (WidgetTester tester) async {
    final FakeBoard board = FakeBoard();
    await open(tester, FakeRadio(<FakeBoard>[board]), size: const Size(320, 2600));
    await link(tester);
    await tester.tap(find.text('SETTINGS'));
    await settle(tester);
    board.commands.clear();
    for (int i = 2; i <= 12; i++) {
      await tester.tap(find.bySemanticsLabel('Colors $i'));
      await settle(tester);
    }
    expect(board.commands, <String>[for (int i = 1; i < 12; i++) 'C $i']);
    expect(find.bySemanticsLabel('Colors 13'), findsNothing);
  });

  testWidgets('adds a wireless button and changes what it does', (WidgetTester tester) async {
    final FakeBoard board = FakeBoard();
    Map<String, Object?> zigbee(int seconds, List<Object?> buttons) => <String, Object?>{
          'zb': <String, Object?>{'j': seconds, 'n': 0, 'w': 0, 'b': buttons},
        };
    board.state = <String, Object?>{...board.state, ...zigbee(0, <Object?>[])};
    await open(tester, FakeRadio(<FakeBoard>[board]), size: const Size(500, 2600));
    await link(tester);
    await tester.tap(find.text('SETTINGS'));
    await settle(tester);
    board.commands.clear();
    await tester.tap(find.text('ADD A BUTTON'));
    await settle(tester);
    expect(board.commands, <String>['Z 74 60']);
    board.change(zigbee(58, <Object?>[]));
    await settle(tester);
    expect(find.text('STOP, 58 S LEFT'), findsOneWidget);
    board.change(zigbee(0, <Object?>[
      <Object?>[0, 87, '3F2A'],
    ]));
    await settle(tester);
    expect(find.text('Button 3F2A'), findsOneWidget);
    expect(find.text('BATTERY 87 %'), findsOneWidget);
    await tester.tap(find.text('RIGHT'));
    await settle(tester);
    await tester.tap(find.text('REMOVE'));
    await settle(tester);
    await tester.tap(find.text('REMOVE').last);
    await settle(tester);
    expect(board.commands, <String>['Z 74 60', 'Z 77 0 2', 'Z 88 0']);
  });

  testWidgets('chooses a screen saver on a narrow phone', (WidgetTester tester) async {
    final FakeBoard board = FakeBoard();
    await open(tester, FakeRadio(<FakeBoard>[board]), size: const Size(320, 3600));
    await link(tester);
    await tester.tap(find.text('SETTINGS'));
    await settle(tester);
    board.commands.clear();
    await tester.tap(find.text('FIREWORKS'));
    await tester.tap(find.text('10 MIN'));
    await tester.tap(find.text('24 HOURS'));
    await tester.tap(find.text('°C'));
    await tester.tap(find.text('SHOW IT NOW'));
    await settle(tester);
    expect(board.commands, <String>['V 5', 'D 2', 'F 1', 'F 2', 'A']);
    board.change(<String, Object?>{
      'sv': <int>[5, 2, 3, 1],
    });
    await settle(tester);
    expect(find.text('ON NOW'), findsOneWidget);
    board.commands.clear();
    await tester.tap(find.text('°F')); // leaves the 24 hours as they are
    await settle(tester);
    expect(board.commands, <String>['F 1']);
  });

  testWidgets('a firmware without screen savers has none in the settings', (WidgetTester tester) async {
    await open(tester, FakeRadio(<FakeBoard>[FakeBoard(hasSavers: false)]), size: const Size(400, 3600));
    await link(tester);
    await tester.tap(find.text('SETTINGS'));
    await settle(tester);
    expect(find.text('BRIGHTNESS'), findsNothing);
    expect(find.text('Brightness'), findsOneWidget);
    expect(find.text('SCREEN SAVER'), findsNothing);
  });

  testWidgets('gives the scoreboard a network and a place', (WidgetTester tester) async {
    final FakeBoard board = FakeBoard();
    await open(tester, FakeRadio(<FakeBoard>[board]), size: const Size(400, 3600));
    await link(tester);
    await tester.tap(find.text('SETTINGS'));
    await settle(tester);
    expect(find.text('Time and weather for Lisbon.'), findsOneWidget);
    await tester.tap(find.text('Wi-Fi and place'));
    await settle(tester);
    board.commands.clear();
    await tester.enterText(find.byType(TextField).at(0), 'Hi');
    await tester.enterText(find.byType(TextField).at(1), 'pass');
    await tester.tap(find.text('CONNECT'));
    await settle(tester);
    expect(board.commands, <String>['Y 78 2 72 105 112 97 115 115']);
    board.send(<String, Object?>{'t': 'net', 's': 4, 'n': 'Hi', 'p': 'Lisbon'});
    await settle(tester);
    expect(find.text('The network did not let the scoreboard in. Check the password.'), findsOneWidget);
    board.commands.clear();
    await tester.enterText(find.byType(TextField).at(2), 'spring');
    await tester.tap(find.text('SEARCH'));
    await settle(tester);
    await tester.tap(find.text('Missouri, United States'));
    await settle(tester);
    expect(board.commands.single, startsWith('Y 80 ${3722 & 0xFF} ${3722 >> 8} '));
    expect(find.text('Missouri, United States'), findsNothing);
    await tester.tap(find.text('FORGET'));
    await settle(tester);
    await tester.tap(find.text('FORGET').last);
    await settle(tester);
    expect(board.commands.last, 'Y 78 0');
  });

  testWidgets('updates the firmware and comes back by itself', (WidgetTester tester) async {
    final FakeBoard before = FakeBoard();
    final FakeBoard after = FakeBoard();
    after.state = <String, Object?>{...after.state, 'version': '0.2.0'};
    before.state = <String, Object?>{...before.state, 'version': '0.1.1'};
    final FakeRadio radio = FakeRadio(<FakeBoard>[before, after]);
    final BoardController controller = await open(tester, radio);
    await link(tester);
    await tester.tap(find.text('SETTINGS'));
    await settle(tester);
    expect(find.byType(SettingsScreen), findsOneWidget);
    await tester.scrollUntilVisible(find.text('UPDATE'), 200);
    await tester.ensureVisible(find.text('UPDATE'));
    await settle(tester);
    await tester.tap(find.text('UPDATE'));
    await settle(tester);
    expect(controller.error, isNull);
    expect(before.received.length, 4000);
    expect(before.commands.last, 'E');
    before.drop(); // it restarts
    await tester.pump();
    await tester.pump(const Duration(milliseconds: 60));
    await settle(tester);
    expect(radio.asked, <String>['aa:bb', 'aa:bb']);
    expect(controller.state, LinkState.linked);
    expect(controller.status?.version, '0.2.0');
    expect(find.byType(SettingsScreen), findsNothing);
  });

  testWidgets('a lost connection closes the settings and says so', (WidgetTester tester) async {
    final FakeBoard board = FakeBoard();
    await open(tester, FakeRadio(<FakeBoard>[board]));
    await link(tester);
    await tester.tap(find.text('SETTINGS'));
    await settle(tester);
    board.drop();
    await settle(tester);
    expect(find.byType(SettingsScreen), findsNothing);
    expect(find.text('The Bluetooth connection was lost.'), findsOneWidget);
  });
}
