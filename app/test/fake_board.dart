import 'dart:async';
import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';

import 'package:crypto/crypto.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:scoreboard/services/board_ble.dart';
import 'package:scoreboard/services/board_exception.dart';
import 'package:scoreboard/services/board_radio.dart';

/// What the firmware sent in its own tests: firmware/test/test_core.cpp writes these files.
Uint8List sample(String name) => File('test/samples/$name').readAsBytesSync();

/// Plays the scoreboard's side of firmware/scoreboard/ble.cpp.
class FakeBoard implements BoardLink {
  FakeBoard({this.max = 512, this.loseAfter, this.hasSavers = true, this.canLook = true}) {
    if (!hasSavers) {
      state.remove('sv');
    }
  }

  /// False plays a firmware from before the screen savers.
  final bool hasSavers;

  /// False plays a firmware that cannot tell which Wi-Fi networks there are.
  final bool canLook;

  final int max;

  /// Pretends a piece went missing after this many bytes.
  final int? loseAfter;

  final StreamController<Uint8List> _events = StreamController<Uint8List>.broadcast();
  final StreamController<Uint8List> _pictures = StreamController<Uint8List>.broadcast();
  final Completer<void> _closed = Completer<void>();
  final BytesBuilder received = BytesBuilder();

  /// Every command, as its letter and its numbers: "T 0".
  final List<String> commands = <String>[];
  final List<bool> hurried = <bool>[];
  Map<String, Object?> state = jsonDecode(utf8.decode(sample('status.json'))) as Map<String, Object?>;
  int size = 0;
  List<int> sum = <int>[];
  int acked = 0;
  int mostWaiting = 0;

  void send(Map<String, Object?> json) => _events.add(Uint8List.fromList(utf8.encode(jsonEncode(json))));

  /// Sends the sample picture in pieces of [room] bytes.
  void paint({int room = 509}) {
    final Uint8List whole = sample('picture.packed');
    final int parts = (whole.length + room - 1) ~/ room;
    for (int i = 0; i < parts; i++) {
      final int end = (i + 1) * room < whole.length ? (i + 1) * room : whole.length;
      _pictures.add(Uint8List.fromList(<int>[7, i, parts, ...whole.sublist(i * room, end)]));
    }
  }

  void change(Map<String, Object?> news) {
    state = <String, Object?>{...state, ...news};
    send(<String, Object?>{'t': 'st'});
  }

  /// Tells which networks it sees, as the firmware does when it was asked to look.
  void sendSeen() {
    for (final String line in const LineSplitter().convert(utf8.decode(sample('seen.jsonl')))) {
      _events.add(Uint8List.fromList(utf8.encode(line)));
    }
  }

  void drop() {
    if (!_closed.isCompleted) {
      _closed.complete();
    }
  }

  @override
  Stream<Uint8List> get events => _events.stream;

  @override
  Stream<Uint8List> get pictures => _pictures.stream;

  @override
  Future<void> get closed => _closed.future;

  @override
  Future<void> hurry(bool on) async => hurried.add(on);

  @override
  Future<void> close() async => drop();

  @override
  Future<Uint8List> read(String characteristic) async {
    expect(characteristic, BoardUuids.status);
    return Uint8List.fromList(utf8.encode(jsonEncode(state)));
  }

  @override
  Future<void> write(String characteristic, Uint8List value, {required bool reply}) async {
    if (characteristic == BoardUuids.data) {
      expect(reply, isFalse);
      expect(value.length, lessThanOrEqualTo(max));
      expect(ByteData.sublistView(value).getUint32(0, Endian.little), received.length);
      received.add(value.sublist(4));
      if (received.length - acked > mostWaiting) {
        mostWaiting = received.length - acked;
      }
      final int? limit = loseAfter;
      if (limit != null && received.length > limit) {
        send(<String, Object?>{'t': 'err', 'of': 'U', 'msg': 'Part of the update was lost on the way.'});
      } else if (received.length - acked >= 2048) {
        final int n = received.length;
        scheduleMicrotask(() {
          acked = n;
          send(<String, Object?>{'t': 'ack', 'n': n});
        });
      }
      return;
    }
    expect(characteristic, BoardUuids.command);
    expect(reply, isTrue);
    final String name = String.fromCharCode(value[0]);
    switch (name) {
      case 'U':
        commands.add(name);
        size = ByteData.sublistView(value).getUint32(1, Endian.little);
        sum = value.sublist(5);
        send(<String, Object?>{'t': 'ok', 'of': 'U', 'max': max});
      case 'E':
        commands.add(name);
        final bool ok =
            received.length == size && sha256.convert(received.toBytes()).bytes.join() == sum.join();
        send(ok
            ? <String, Object?>{'t': 'ok', 'of': 'E'}
            : <String, Object?>{'t': 'err', 'of': 'E', 'msg': 'The update was damaged on the way.'});
      case 'P':
        commands.add(name);
        final List<String> lines = const LineSplitter().convert(utf8.decode(sample('sports.jsonl')));
        for (final String line in lines) {
          _events.add(Uint8List.fromList(utf8.encode(line)));
        }
        if (hasSavers) {
          for (final String line in const LineSplitter().convert(utf8.decode(sample('savers.jsonl')))) {
            _events.add(Uint8List.fromList(utf8.encode(canLook ? line : line.replaceAll(',"l":1', ''))));
          }
        }
        send(<String, Object?>{'t': 'sports', 'n': lines.length});
      case 'R':
        commands.add(name);
        paint();
      default:
        commands.add(<Object>[name, ...value.sublist(1)].join(' '));
    }
  }
}

/// A radio with one scoreboard in reach.
class FakeRadio implements BoardRadio {
  FakeRadio(this.boards);

  /// One for each connection, in order. When they run out, connecting fails.
  final List<FakeBoard> boards;
  final List<String> asked = <String>[];

  @override
  bool get hasPicker => false;

  @override
  Future<FoundBoard?> pick() async => null;

  @override
  Stream<List<FoundBoard>> scan() => Stream<List<FoundBoard>>.value(
        const <FoundBoard>[FoundBoard(id: 'aa:bb', name: 'Scoreboard', signal: -52)],
      );

  @override
  Future<BoardLink> connect(String id) async {
    asked.add(id);
    if (boards.isEmpty) {
      throw const BoardException('Could not reach the scoreboard.');
    }
    return boards.removeAt(0);
  }
}
