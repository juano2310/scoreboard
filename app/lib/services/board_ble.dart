import 'dart:async';
import 'dart:convert';
import 'dart:math' as math;
import 'dart:typed_data';

import 'package:crypto/crypto.dart';

import 'board_exception.dart';
import 'picture.dart';

/// Bluetooth identifiers of the scoreboard's service (firmware/scoreboard/ble.cpp).
abstract final class BoardUuids {
  static const String service = '5c0e0001-b0a2-4d35-9c64-526973736f21';
  static const String info = '5c0e0002-b0a2-4d35-9c64-526973736f21';
  static const String status = '5c0e0003-b0a2-4d35-9c64-526973736f21';
  static const String command = '5c0e0004-b0a2-4d35-9c64-526973736f21';
  static const String data = '5c0e0005-b0a2-4d35-9c64-526973736f21';
  static const String event = '5c0e0006-b0a2-4d35-9c64-526973736f21';
  static const String picture = '5c0e0007-b0a2-4d35-9c64-526973736f21';
}

/// The three buttons, as the firmware numbers them.
abstract final class BoardButton {
  static const int left = 0;
  static const int bar = 1;
  static const int right = 2;
}

/// An open, paired connection. board_radio.dart has the real one, tests bring their own.
abstract class BoardLink {
  Future<Uint8List> read(String characteristic);

  /// [reply] waits until the scoreboard has confirmed the write.
  Future<void> write(String characteristic, Uint8List value, {required bool reply});

  /// What the scoreboard sends on the event characteristic.
  Stream<Uint8List> get events;

  /// What it sends on the picture characteristic.
  Stream<Uint8List> get pictures;

  /// Completes when the connection is gone.
  Future<void> get closed;

  /// Asks for a quicker connection while a lot is sent, and for the usual one afterwards.
  Future<void> hurry(bool on);

  Future<void> close();
}

int _int(Map<String, Object?> json, String key) => (json[key] as num?)?.toInt() ?? 0;

/// One of a sport's own options, such as "best of" or the length of a half.
class SportOption {
  const SportOption({required this.name, required this.chosen, required this.isSwitch, required this.values});

  final String name;

  /// Which of [values] is set.
  final int chosen;

  /// The values mean off and on.
  final bool isSwitch;
  final List<int> values;

  String text(int i) => isSwitch ? (values[i] == 0 ? 'Off' : 'On') : '${values[i]}';

  static SportOption fromJson(Map<String, Object?> json) => SportOption(
        name: (json['n'] as String?) ?? '',
        chosen: _int(json, 'i'),
        isSwitch: _int(json, 'on') == 1,
        values: <int>[
          for (final Object? v in (json['v'] as List<Object?>?) ?? const <Object?>[])
            if (v is num) v.toInt(),
        ],
      );
}

/// The colours of the two teams, as 0xRRGGBB.
class TeamColors {
  const TeamColors(this.first, this.second);

  final int first;
  final int second;
}

/// What a wireless button does. The same numbers as ZBL_LEFT and so on in the firmware.
enum ButtonRole {
  left('Left'),
  bar('Bar'),
  right('Right'),
  off('Off');

  const ButtonRole(this.label);

  final String label;
}

/// A Zigbee button that belongs to the scoreboard.
class WirelessButton {
  const WirelessButton({required this.role, required this.battery, required this.address});

  final ButtonRole role;

  /// In percent, null until the button has said it.
  final int? battery;

  /// The end of its own address, to tell two apart.
  final String address;
}

/// The Zigbee board and its buttons.
class Wireless {
  const Wireless({required this.joinSeconds, required this.presses, required this.last, required this.buttons});

  /// How long a new button may still join. 0 when none may.
  final int joinSeconds;

  /// Counts presses, and starts again at 256.
  final int presses;

  /// Which button was pressed last. Says nothing while [presses] is 0.
  final int last;
  final List<WirelessButton> buttons;

  static Wireless fromJson(Map<String, Object?> json) => Wireless(
        joinSeconds: _int(json, 'j'),
        presses: _int(json, 'n'),
        last: _int(json, 'w'),
        buttons: <WirelessButton>[
          for (final Object? b in (json['b'] as List<Object?>?) ?? const <Object?>[])
            if (b is List<Object?> && b.length == 3) _button(b),
        ],
      );

  static WirelessButton _button(List<Object?> b) {
    final Object? role = b[0];
    final Object? battery = b[1];
    return WirelessButton(
      role: role is int && role >= 0 && role < ButtonRole.values.length ? ButtonRole.values[role] : ButtonRole.off,
      battery: battery is int && battery >= 0 ? battery : null,
      address: '${b[2]}',
    );
  }
}

/// The screen saver, as it is set.
class SaverSettings {
  const SaverSettings({
    required this.chosen,
    required this.wait,
    required this.hours24,
    required this.celsius,
    required this.on,
  });

  /// Which of [BoardBle.savers].
  final int chosen;

  /// Which of [waits].
  final int wait;
  final bool hours24;
  final bool celsius;

  /// It is on the display right now.
  final bool on;

  /// Minutes without a press until it starts, as the firmware numbers them.
  static const List<int> waits = <int>[1, 5, 10, 30];

  /// Null for a firmware that has no screen savers.
  static SaverSettings? fromJson(Object? json) {
    if (json is! List<Object?> || json.length < 4 || json.any((Object? v) => v is! int)) {
      return null;
    }
    final List<int> v = json.cast<int>();
    return SaverSettings(chosen: v[0], wait: v[1], hours24: v[2] & 1 != 0, celsius: v[2] & 2 != 0, on: v[3] == 1);
  }
}

/// How the scoreboard gets on with Wi-Fi. The same numbers as NET_OFF and so on in the firmware.
enum NetworkState {
  off('Not set up'),
  busy('Connecting'),
  works('Works'),
  notFound('Not found'),
  refused('Could not join'),
  noAnswer('No answer'),
  noPlace('No place yet');

  const NetworkState(this.label);

  final String label;
}

/// The network the scoreboard gets the time and the weather from. It never tells the password.
class BoardNetwork {
  const BoardNetwork({required this.state, required this.name, required this.place, this.canLook = false});

  final NetworkState state;
  final String name;
  final String place;

  /// The firmware can tell which networks there are, see [BoardBle.look].
  final bool canLook;

  static BoardNetwork fromJson(Map<String, Object?> json) {
    final int s = _int(json, 's');
    return BoardNetwork(
      state: s >= 0 && s < NetworkState.values.length ? NetworkState.values[s] : NetworkState.off,
      name: (json['n'] as String?) ?? '',
      place: (json['p'] as String?) ?? '',
      canLook: _int(json, 'l') == 1,
    );
  }
}

/// What it takes to join a network. The same numbers as SB_SEEN_OPEN and so on in the firmware.
enum NetworkLock { open, password, user }

/// A Wi-Fi network in reach of the scoreboard.
class SeenNetwork {
  const SeenNetwork({required this.name, required this.signal, required this.lock});

  final String name;

  /// In dBm: -40 is near, -90 is hardly there.
  final int signal;
  final NetworkLock lock;

  /// The same as 1 to 4.
  int get bars => signal >= -55 ? 4 : signal >= -67 ? 3 : signal >= -78 ? 2 : 1;

  static SeenNetwork fromJson(Map<String, Object?> json) => SeenNetwork(
        name: (json['n'] as String?) ?? '',
        signal: _int(json, 'q'),
        lock: NetworkLock.values[_int(json, 'k').clamp(0, NetworkLock.values.length - 1)],
      );
}

class Sport {
  const Sport({required this.index, required this.name, required this.group, required this.note});

  final int index;
  final String name;
  final String group;

  /// How it is scored, in a sentence or two. Empty when the connection was too slow for it.
  final String note;
}

/// What the scoreboard says about the game and its settings.
class BoardStatus {
  const BoardStatus({
    required this.board,
    required this.version,
    required this.sport,
    required this.inMenu,
    required this.canEndPeriod,
    required this.inPlay,
    required this.swapped,
    required this.colors,
    required this.brightness,
    required this.hasButtons,
    required this.keys,
    required this.options,
    required this.palette,
    this.wireless,
    this.saver,
  });

  final String board;
  final String version;
  final int sport;
  final bool inMenu;
  final bool canEndPeriod;

  /// A new game would throw a score away.
  final bool inPlay;
  final bool swapped;
  final int colors;
  final int brightness;

  /// The button board answers.
  final bool hasButtons;

  /// What a short press of each button does right now. Empty when it does nothing.
  final List<String> keys;
  final List<SportOption> options;

  /// Null when no Zigbee board is connected.
  final Wireless? wireless;

  /// Null when the firmware is too old for screen savers.
  final SaverSettings? saver;

  /// The colour sets to choose from.
  final List<TeamColors> palette;

  /// The team colour on the left (0) or the right (1) of the display.
  int sideColor(int side) {
    if (colors >= palette.length) {
      return 0xF2F1EC;
    }
    final TeamColors pair = palette[colors];
    return (side == 0) != swapped ? pair.first : pair.second;
  }

  String key(int button) => button < keys.length ? keys[button] : '';

  static BoardStatus fromJson(Map<String, Object?> json) => BoardStatus(
        wireless: json['zb'] is Map<String, Object?> ? Wireless.fromJson(json['zb']! as Map<String, Object?>) : null,
        saver: SaverSettings.fromJson(json['sv']),
        board: (json['board'] as String?) ?? '',
        version: (json['version'] as String?) ?? '',
        sport: _int(json, 'sport'),
        inMenu: _int(json, 'menu') == 1,
        canEndPeriod: _int(json, 'next') == 1,
        inPlay: _int(json, 'live') == 1,
        swapped: _int(json, 'swap') == 1,
        colors: _int(json, 'colors'),
        brightness: _int(json, 'bright'),
        hasButtons: _int(json, 'buttons') == 1,
        keys: <String>[
          for (final Object? k in (json['keys'] as List<Object?>?) ?? const <Object?>[])
            if (k is String) k,
        ],
        options: <SportOption>[
          for (final Object? o in (json['opts'] as List<Object?>?) ?? const <Object?>[])
            if (o is Map<String, Object?>) SportOption.fromJson(o),
        ],
        palette: _palette(json['inks'], json['sets']),
      );

  /// The colours come once, six digits each, and every set as two letters: a is the first colour.
  static List<TeamColors> _palette(Object? inks, Object? sets) {
    if (inks is! String || sets is! String) {
      return const <TeamColors>[];
    }
    int ink(int at) {
      final int i = (sets.codeUnitAt(at) - 0x61) * 6;
      return i < 0 || i + 6 > inks.length ? 0xF2F1EC : int.tryParse(inks.substring(i, i + 6), radix: 16) ?? 0xF2F1EC;
    }

    return <TeamColors>[for (int s = 0; s + 1 < sets.length; s += 2) TeamColors(ink(s), ink(s + 1))];
  }
}

/// Talks to the scoreboard over an open Bluetooth connection.
class BoardBle {
  BoardBle(this.link, {this.patience = const Duration(seconds: 12)}) {
    _incoming = link.events.listen(_received);
    _painted = link.pictures.listen(_receivedPicture);
    unawaited(link.closed.then((_) {
      _gone = true;
      if (!_events.isClosed) {
        _events.addError(const BoardException(_lost));
      }
    }));
  }

  static const String _lost = 'The Bluetooth connection was lost.';
  static const String _silent = 'The scoreboard did not answer over Bluetooth.';

  /// Bytes that may be on the way before the scoreboard has confirmed them (WINDOW in ble.cpp).
  static const int window = 8192;

  final BoardLink link;

  /// How long to wait for an answer.
  final Duration patience;

  final StreamController<Map<String, Object?>> _events = StreamController<Map<String, Object?>>.broadcast();
  final StreamController<LedPicture> _pictures = StreamController<LedPicture>.broadcast();

  /// The names of the screen savers. They come along with the [sports].
  final List<String> savers = <String>[];
  final PictureAssembler _assembler = PictureAssembler();
  late final StreamSubscription<Uint8List> _incoming;
  late final StreamSubscription<Uint8List> _painted;
  bool _gone = false;

  /// The display, each time it changes.
  Stream<LedPicture> get pictures => _pictures.stream;

  /// Fires when the status changed: read it again. Ends in silence when the connection is lost.
  Stream<void> get changes => _events.stream
      .handleError((Object _) {})
      .where((Map<String, Object?> e) => e['t'] == 'st');

  /// The network, when it is asked for with the [sports] and each time it changes.
  Stream<BoardNetwork> get networks => _events.stream
      .handleError((Object _) {})
      .where((Map<String, Object?> e) => e['t'] == 'net')
      .map(BoardNetwork.fromJson);

  void _received(Uint8List value) {
    if (_events.isClosed) {
      return;
    }
    try {
      final Object? json = jsonDecode(utf8.decode(value, allowMalformed: true));
      if (json is Map<String, Object?>) {
        _events.add(json);
      }
    } on FormatException catch (_) {
      // A message cut short by a small packet size. The caller's wait runs out or the next one answers.
    }
  }

  void _receivedPicture(Uint8List piece) {
    final Uint8List? whole = _assembler.add(piece);
    if (whole == null || _pictures.isClosed) {
      return;
    }
    try {
      _pictures.add(LedPicture.unpack(whole));
    } on FormatException catch (_) {
      // The next one will do.
    }
  }

  Future<BoardStatus> status() async {
    final Object? json;
    try {
      json = jsonDecode(utf8.decode(await link.read(BoardUuids.status), allowMalformed: true));
    } catch (_) {
      throw const BoardException(_silent);
    }
    if (json is! Map<String, Object?> || json['board'] == null) {
      throw const BoardException(_silent);
    }
    return BoardStatus.fromJson(json);
  }

  Future<void> _send(String characteristic, List<int> value, {bool reply = true}) async {
    if (_gone) {
      throw const BoardException(_lost);
    }
    try {
      await link.write(characteristic, value is Uint8List ? value : Uint8List.fromList(value), reply: reply);
    } catch (_) {
      throw BoardException(_gone ? _lost : 'The scoreboard did not take the message. Try again.');
    }
  }

  Future<void> _command(String name, [List<int> rest = const <int>[]]) =>
      _send(BoardUuids.command, <int>[name.codeUnitAt(0), ...rest]);

  // ---- the game. The picture and the status that follow show what it did.

  /// A short press of a button.
  Future<void> tap(int button) => _command('T', <int>[button]);

  /// A long press: takes the last score back, or opens the menu.
  Future<void> hold(int button) => _command('H', <int>[button]);

  /// Chooses a sport and starts a new game.
  Future<void> select(int sport) => _command('S', <int>[sport]);
  Future<void> newGame() => _command('G');
  Future<void> endPeriod() => _command('N');
  Future<void> swapSides() => _command('W');
  Future<void> setOption(int option, int choice) => _command('O', <int>[option, choice]);
  Future<void> setColors(int choice) => _command('C', <int>[choice]);
  Future<void> setBrightness(int level) => _command('L', <int>[level]);

  Future<void> setSaver(int choice) => _command('V', <int>[choice]);
  Future<void> setSaverWait(int choice) => _command('D', <int>[choice]);
  Future<void> setUnits({required bool hours24, required bool celsius}) =>
      _command('F', <int>[(hours24 ? 1 : 0) + (celsius ? 2 : 0)]);
  Future<void> showSaver() => _command('A');

  /// The most the firmware keeps, in bytes.
  static const int longestNetwork = 32;
  static const int longestPassword = 64;
  static const int longestPlace = 32;

  /// Gives the scoreboard a Wi-Fi network. An empty [name] makes it forget the one it has.
  Future<void> setNetwork(String name, String password) {
    final List<int> ssid = utf8.encode(name);
    final List<int> secret = utf8.encode(password);
    if (ssid.length > longestNetwork || secret.length > longestPassword) {
      throw const BoardException('The name or the password is too long for a Wi-Fi network.');
    }
    return _command('Y', <int>['N'.codeUnitAt(0), ssid.length, ...ssid, ...secret]);
  }

  /// The networks the scoreboard sees, the strongest first. It can only use these: they are all 2.4 GHz.
  Future<List<SeenNetwork>> look() async {
    final List<SeenNetwork> seen = <SeenNetwork>[];
    final Completer<void> done = Completer<void>();
    final StreamSubscription<Map<String, Object?>> sub = _events.stream.listen(
      (Map<String, Object?> e) {
        if (done.isCompleted) {
          return;
        }
        if (e['t'] == 'wf') {
          seen.add(SeenNetwork.fromJson(e));
        } else if (e['t'] == 'wfs') {
          _int(e, 'n') < 0
              ? done.completeError(const BoardException('The scoreboard could not look for networks. Try again.'))
              : done.complete();
        }
      },
      onError: (Object error) {
        if (!done.isCompleted) {
          done.completeError(error);
        }
      },
    );
    done.future.ignore();
    try {
      await _command('Y', <int>['S'.codeUnitAt(0)]);
      // It takes a few seconds, and up to half a minute more when it is just getting the weather.
      await done.future.timeout(
        patience * 4,
        onTimeout: () => throw const BoardException('The list of networks did not arrive. Try again.'),
      );
    } finally {
      await sub.cancel();
    }
    return seen;
  }

  /// Where the weather is for. A hundredth of a degree is about a kilometre.
  Future<void> setPlace(String name, double latitude, double longitude) {
    final ByteData at = ByteData(4)
      ..setInt16(0, (latitude * 100).round(), Endian.little)
      ..setInt16(2, (longitude * 100).round(), Endian.little);
    String short = name;
    while (utf8.encode(short).length > longestPlace) {
      short = String.fromCharCodes(short.runes.toList()..removeLast());
    }
    return _command('Y', <int>['P'.codeUnitAt(0), ...at.buffer.asUint8List(), ...utf8.encode(short)]);
  }

  /// Lets a new wireless button join for [seconds], 0 stops.
  Future<void> letButtonIn(int seconds) => _command('Z', <int>['J'.codeUnitAt(0), seconds]);
  Future<void> setButtonRole(int button, ButtonRole role) =>
      _command('Z', <int>['M'.codeUnitAt(0), button, role.index]);
  Future<void> forgetButton(int button) => _command('Z', <int>['X'.codeUnitAt(0), button]);

  /// Asks for the picture that is on now. The scoreboard sends the ones after it by itself.
  Future<void> askPicture() => _command('R');

  /// Every sport this scoreboard knows. It is the scoreboard's list, so a newer firmware brings its
  /// new sports along without a new app.
  Future<List<Sport>> sports() async {
    final List<Sport> found = <Sport>[];
    final Completer<void> done = Completer<void>();
    final StreamSubscription<Map<String, Object?>> sub = _events.stream.listen(
      (Map<String, Object?> e) {
        if (e['t'] == 'sp') {
          found.add(Sport(
            index: _int(e, 'i'),
            name: (e['n'] as String?) ?? '',
            group: (e['g'] as String?) ?? '',
            note: (e['d'] as String?) ?? '',
          ));
        } else if (e['t'] == 'sv' && _int(e, 'i') == savers.length) {
          savers.add((e['n'] as String?) ?? '');
        } else if (e['t'] == 'sports' && !done.isCompleted) {
          done.complete();
        }
      },
      onError: (Object error) {
        if (!done.isCompleted) {
          done.completeError(error);
        }
      },
    );
    done.future.ignore();
    savers.clear();
    try {
      await _command('P');
      await done.future.timeout(
        patience,
        onTimeout: () => throw const BoardException('The list of sports did not arrive. Try again.'),
      );
    } finally {
      await sub.cancel();
    }
    return found;
  }

  // ---- the firmware

  /// Sends a command and waits for its "ok"; an "err" becomes a [BoardException].
  Future<Map<String, Object?>> _ask(String name, List<int> rest, {Duration? limit}) async {
    final Completer<Map<String, Object?>> answer = Completer<Map<String, Object?>>();
    final StreamSubscription<Map<String, Object?>> sub = _events.stream.listen(
      (Map<String, Object?> e) {
        if (answer.isCompleted) {
          return;
        }
        if (e['t'] == 'err') {
          answer.completeError(BoardException((e['msg'] as String?) ?? 'The scoreboard refused it.'));
        } else if (e['t'] == 'ok' && e['of'] == name) {
          answer.complete(e);
        }
      },
      onError: (Object error) {
        if (!answer.isCompleted) {
          answer.completeError(error);
        }
      },
    );
    // The answer may fail while the write is still under way; it is awaited below.
    answer.future.ignore();
    try {
      await _command(name, rest);
      return await answer.future.timeout(
        limit ?? patience,
        onTimeout: () => throw const BoardException(_silent),
      );
    } finally {
      await sub.cancel();
    }
  }

  /// Installs [image]. The scoreboard checks it, answers, and restarts with it.
  Future<void> update(Uint8List image, void Function(double done) onProgress) async {
    final ByteData size = ByteData(4)..setUint32(0, image.length, Endian.little);
    int acknowledged = 0;
    Object? failure;
    Completer<void> news = Completer<void>();
    void wake() {
      if (!news.isCompleted) {
        news.complete();
      }
    }

    final StreamSubscription<Map<String, Object?>> sub = _events.stream.listen(
      (Map<String, Object?> e) {
        if (e['t'] == 'ack') {
          acknowledged = math.max(acknowledged, _int(e, 'n'));
          onProgress(acknowledged / image.length);
          wake();
        } else if (e['t'] == 'err') {
          failure = BoardException((e['msg'] as String?) ?? 'The update failed.');
          wake();
        }
      },
      onError: (Object error) {
        failure = error;
        wake();
      },
    );
    try {
      await link.hurry(true);
      await _command('X'); // drop what an interrupted update left behind
      final Map<String, Object?> ready = await _ask(
        'U',
        <int>[...size.buffer.asUint8List(), ...sha256.convert(image).bytes],
      );
      final int longest = ((ready['max'] as num?)?.toInt() ?? 20).clamp(20, 512);
      final int piece = longest - 4;

      int sent = 0;
      while (sent < image.length) {
        final int n = math.min(piece, image.length - sent);
        while (failure == null && sent + n - acknowledged > window) {
          news = Completer<void>();
          await news.future.timeout(
            patience,
            onTimeout: () => throw const BoardException('The scoreboard stopped answering. Try again.'),
          );
        }
        final Object? problem = failure;
        if (problem != null) {
          throw problem;
        }
        final Uint8List packet = Uint8List(4 + n);
        ByteData.sublistView(packet).setUint32(0, sent, Endian.little);
        packet.setRange(4, 4 + n, image, sent);
        await _send(BoardUuids.data, packet, reply: false);
        sent += n;
      }
      await _ask('E', <int>[], limit: patience * 4);
      onProgress(1);
    } catch (_) {
      if (!_gone) {
        try {
          await _command('X');
        } on BoardException catch (_) {
          // The scoreboard gives up by itself after a while.
        }
      }
      rethrow;
    } finally {
      await sub.cancel();
      if (!_gone) {
        await link.hurry(false);
      }
    }
  }

  Future<void> close() async {
    _gone = true;
    await _incoming.cancel();
    await _painted.cancel();
    await _events.close();
    await _pictures.close();
    await link.close();
  }
}
