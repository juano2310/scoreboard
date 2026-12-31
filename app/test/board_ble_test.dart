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
