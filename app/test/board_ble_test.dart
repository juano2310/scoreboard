import 'dart:convert';
import 'dart:typed_data';

import 'package:flutter_test/flutter_test.dart';
import 'package:scoreboard/services/board_ble.dart';
import 'package:scoreboard/services/board_exception.dart';
import 'package:scoreboard/services/picture.dart';

import 'fake_board.dart';

Uint8List image(int size) =>
    Uint8List.fromList(List<int>.generate(size, (int i) => (i * 7 + i ~/ 251) & 0xFF));

BoardStatus statusOf(String file) =>
    BoardStatus.fromJson(jsonDecode(utf8.decode(sample(file))) as Map<String, Object?>);

void main() {
  test('the status the firmware writes is read', () {
    final BoardStatus status = statusOf('status.json'); // basketball, the clock running
    expect(status.board, '64x32');
    expect(status.version, '1.2.3');
    expect(status.keys, <String>['Score', 'Stop', 'Score']);
    expect(status.canEndPeriod, isTrue);
    expect(status.inPlay, isTrue);
    expect(status.options.single.values, <int>[10, 12, 8, 6]);
    expect(status.palette, hasLength(12));
    expect(status.palette[4].first, 0xFF3C3C); // red and blue
    expect(status.palette[4].second, 0x3264FF);
    expect(status.sideColor(0), 0xFF6A3D);
    expect(status.sideColor(1), 0x57A6FF);
    expect(status.wireless?.joinSeconds, 180);
    expect(status.wireless?.buttons, hasLength(6));
    expect(status.wireless?.buttons[2].role, ButtonRole.bar);
    expect(status.wireless?.buttons[2].battery, 100);
    expect(status.wireless?.buttons[3].battery, isNull);
    expect(status.wireless?.buttons[4].role, ButtonRole.off);
    expect(status.wireless?.buttons[0].address, '3F2A');

    expect(status.saver?.chosen, 0);
    expect(SaverSettings.waits[status.saver!.wait], 5);
    expect(status.saver?.hours24, isFalse);
    expect(status.saver?.celsius, isFalse);
    expect(status.saver?.on, isFalse);

    final BoardStatus padel = statusOf('status-padel.json');
    expect(padel.options.last.isSwitch, isTrue);
    expect(padel.options.last.text(0), 'On');
    expect(padel.inPlay, isFalse);
    expect(padel.wireless, isNull); // no Zigbee board
  });

  test('swapped sides swap the colours', () {
    final Map<String, Object?> json = jsonDecode(utf8.decode(sample('status.json'))) as Map<String, Object?>;
    final BoardStatus status = BoardStatus.fromJson(<String, Object?>{...json, 'swap': 1});
    expect(status.sideColor(0), 0x57A6FF);
    expect(status.sideColor(1), 0xFF6A3D);
  });

  test('all sports arrive, with their notes', () async {
    final List<Sport> sports = await BoardBle(FakeBoard()).sports();
    expect(sports, hasLength(35));
    expect(sports.first.name, 'Table tennis');
    expect(sports.every((Sport s) => s.note.isNotEmpty && s.group.isNotEmpty), isTrue);
  });

  test('the screen savers and the network come along with the sports', () async {
    final BoardBle board = BoardBle(FakeBoard());
    final Future<BoardNetwork> network = board.networks.first;
    await board.sports();
    expect(board.savers.take(3), <String>['Mix', 'None', 'Screen off']);
    expect(board.savers.last, 'Weather');
    expect((await network).state, NetworkState.works);
    expect((await network).name, 'Corner "Bar"');
    expect((await network).place, 'Lisbon');
    expect((await network).canLook, isTrue);
    await board.sports(); // asked for again, they are not there twice
    expect(board.savers.toSet(), hasLength(board.savers.length));

    final BoardBle old = BoardBle(FakeBoard(hasSavers: false));
    expect(await old.sports(), hasLength(35));
    expect(old.savers, isEmpty);
    expect((await old.status()).saver, isNull);
  });

  test('the networks in reach arrive as the firmware sends them', () async {
    final FakeBoard fake = FakeBoard();
    final BoardBle board = BoardBle(fake);
    final Future<List<SeenNetwork>> look = board.look();
    await Future<void>.delayed(Duration.zero);
    expect(fake.commands, <String>['Y 83']);
    fake.sendSeen();
    final List<SeenNetwork> seen = await look;
    expect(<String>[for (final SeenNetwork n in seen) n.name], <String>['Corner "Bar"', 'Guests', 'Office', 'Café']);
    expect(<NetworkLock>[for (final SeenNetwork n in seen) n.lock],
        <NetworkLock>[NetworkLock.password, NetworkLock.open, NetworkLock.user, NetworkLock.password]);
    expect(<int>[for (final SeenNetwork n in seen) n.bars], <int>[4, 3, 2, 1]);
  });

  test('screen saver, network and place are sent as the firmware expects them', () async {
    final FakeBoard fake = FakeBoard();
    final BoardBle board = BoardBle(fake);
    await board.setSaver(4);
    await board.setSaverWait(3);
    await board.setUnits(hours24: true, celsius: false);
    await board.setUnits(hours24: false, celsius: true);
    await board.showSaver();
    await board.setNetwork('Ab', 'xyz');
    await board.setNetwork('', '');
    await board.setPlace('Rio', -22.91, 178.004);
    expect(fake.commands, <String>[
      'V 4', 'D 3', 'F 1', 'F 2', 'A', //
      'Y 78 2 65 98 120 121 122', 'Y 78 0',
      'Y 80 ${-2291 & 0xFF} ${(-2291 >> 8) & 0xFF} ${17800 & 0xFF} ${17800 >> 8} 82 105 111',
    ]);
    // a long name is cut between two letters, never inside one
    fake.commands.clear();
    await board.setPlace('é' * 20, 0, 0);
    expect(fake.commands.single.split(' '), hasLength(1 + 1 + 4 + 32));
    expect(() => board.setNetwork('n' * 33, ''), throwsA(isA<BoardException>()));
    expect(() => board.setNetwork('n', 'p' * 65), throwsA(isA<BoardException>()));
  });

  test('buttons and settings are sent as the firmware expects them', () async {
    final FakeBoard fake = FakeBoard();
    final BoardBle board = BoardBle(fake);
    await board.tap(BoardButton.left);
    await board.hold(BoardButton.right);
    await board.select(11);
    await board.setOption(1, 2);
    await board.setBrightness(3);
    await board.setColors(1);
    await board.swapSides();
    await board.newGame();
    await board.endPeriod();
    await board.letButtonIn(60);
    await board.setButtonRole(1, ButtonRole.right);
    await board.forgetButton(0);
    expect(fake.commands, <String>[
      'T 0', 'H 2', 'S 11', 'O 1 2', 'L 3', 'C 1', 'W', 'G', 'N', //
      'Z 74 60', 'Z 77 1 2', 'Z 88 0',
    ]);
  });

  test('the display comes through in large and in small pieces', () async {
    for (final int room in <int>[509, 100, 17]) {
      final FakeBoard fake = FakeBoard();
      final Future<LedPicture> next = BoardBle(fake).pictures.first;
      fake.paint(room: room);
      expect((await next).colors, contains(0xFF6A3D));
    }
  });

  test('an update arrives whole and never runs ahead of the scoreboard', () async {
    for (final int max in <int>[20, 182, 512]) {
      final FakeBoard fake = FakeBoard(max: max);
      final Uint8List sent = image(50001);
      double done = 0;
      await BoardBle(fake).update(sent, (double d) => done = d);
      expect(fake.received.toBytes(), sent);
      expect(fake.mostWaiting, lessThanOrEqualTo(BoardBle.window));
      expect(fake.commands, <String>['X', 'U', 'E']);
      expect(fake.hurried, <bool>[true, false]);
      expect(done, 1);
    }
  });

  test('an update stops with the reason the scoreboard gives', () async {
    final FakeBoard fake = FakeBoard(loseAfter: 9000);
    await expectLater(
      BoardBle(fake).update(image(50000), (double _) {}),
      throwsA(isA<BoardException>().having((BoardException e) => e.message, 'message', contains('lost on the way'))),
    );
    expect(fake.commands.last, 'X');
    expect(fake.commands, isNot(contains('E')));
  });

  test('a lost connection ends a wait', () async {
    final FakeBoard fake = FakeBoard();
    final BoardBle board = BoardBle(fake);
    fake.drop();
    await Future<void>.delayed(Duration.zero);
    await expectLater(board.sports(), throwsA(isA<BoardException>()));
  });
}
