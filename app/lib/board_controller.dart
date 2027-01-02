import 'dart:async';

import 'package:flutter/foundation.dart';
import 'package:shared_preferences/shared_preferences.dart';

import 'services/board_ble.dart';
import 'services/board_exception.dart';
import 'services/board_radio.dart';
import 'services/firmware_feed.dart';
import 'services/picture.dart';
import 'services/place_search.dart';

enum LinkState { off, searching, connecting, linked }

/// Everything the screens show: the connection, the game, the display and the firmware.
class BoardController extends ChangeNotifier {
  BoardController({
    this.radio = const UniversalBoardRadio(),
    FirmwareFeed? feed,
    PlaceSearch? places,
    this.keepAwake,
    this.restartTime = const Duration(seconds: 6),
  })  : feed = feed ?? FirmwareFeed(),
        places = places ?? PlaceSearch();

  static const String _lastKey = 'board.last';
  static const String _playedKey = 'sports.played';
  static const int _playedMost = 7;

  final BoardRadio radio;
  final FirmwareFeed feed;
  final PlaceSearch places;

  /// Keeps the phone's screen on while it is the remote.
  final Future<void> Function({required bool enable})? keepAwake;

  /// How long the scoreboard needs to start again after an update.
  final Duration restartTime;

  LinkState state = LinkState.off;
  List<FoundBoard> found = <FoundBoard>[];

  /// A search came to its end.
  bool searched = false;
  BoardStatus? status;
  List<Sport> sports = <Sport>[];

  /// The names of the sports that were played, the latest first. Kept on the phone.
  List<String> _played = <String>[];

  /// The names of the screen savers, and the network behind two of them. Empty and null for a firmware
  /// that has none.
  List<String> savers = <String>[];
  BoardNetwork? network;
  String? error;
  String? note;

  /// The display. Apart from the rest because it changes many times a second.
  final ValueNotifier<LedPicture?> picture = ValueNotifier<LedPicture?>(null);

  /// An update runs: a step in words, and how far it is.
  String? updateStep;
  double? updateDone;

  BoardBle? _board;
  String? _id;
  bool _restarting = false;
  bool _reading = false;
  bool _readAgain = false;
  bool _disposed = false;
  StreamSubscription<List<FoundBoard>>? _scan;
  StreamSubscription<void>? _changes;
  StreamSubscription<LedPicture>? _pictures;
  StreamSubscription<BoardNetwork>? _networks;

  bool get updating => updateStep != null;

  Sport? get sport {
    final int? index = status?.sport;
    for (final Sport s in sports) {
      if (s.index == index) {
        return s;
      }
    }
    return null;
  }

  /// What was played before the sport that is on now, the latest first.
  List<Sport> get playedLately => <Sport>[
        for (final String name in _played)
          for (final Sport s in sports)
            if (s.name == name && s.index != status?.sport) s,
      ];

  /// Keeps the sport that is on now, whether it was chosen here or on the scoreboard.
  Future<void> _notePlayed() async {
    final String? now = sport?.name;
    if (now == null || (_played.isNotEmpty && _played.first == now)) {
      return;
    }
    _played = <String>[now, ..._played.where((String name) => name != now)].take(_playedMost).toList();
    final SharedPreferences prefs = await SharedPreferences.getInstance();
    await prefs.setStringList(_playedKey, _played);
  }

  void _show(VoidCallback change) {
    if (_disposed) {
      return;
    }
    change();
    notifyListeners();
  }

  void clearError() => _show(() => error = null);

  static String _words(Object e, String otherwise) => e is BoardException ? e.message : otherwise;

  /// Goes back to the scoreboard that was used last, where the system lets an app do that.
  Future<void> start() async {
    if (radio.hasPicker) {
      return;
    }
    final SharedPreferences prefs = await SharedPreferences.getInstance();
    final String? last = prefs.getString(_lastKey);
    if (last != null && state == LinkState.off) {
      await connect(last, quietly: true);
    }
  }

  Future<void> find() async {
    _show(() {
      error = null;
      note = null;
      found = <FoundBoard>[];
      searched = false;
    });
    if (radio.hasPicker) {
      try {
        final FoundBoard? board = await radio.pick();
        if (board != null) {
          await connect(board.id);
        }
      } catch (e) {
        _show(() => error = _words(e, 'Could not look for the scoreboard.'));
      }
      return;
    }
    await _scan?.cancel();
    _show(() => state = LinkState.searching);
    _scan = radio.scan().listen(
      (List<FoundBoard> list) => _show(() => found = list),
      onError: (Object e) => _show(() => error = _words(e, 'Could not look for the scoreboard.')),
      onDone: () => _show(() {
        _scan = null;
        searched = true;
        if (state == LinkState.searching) {
          state = LinkState.off;
        }
      }),
    );
  }

  /// Returns whether it worked. [quietly] leaves out the error: nobody asked for this try.
  Future<bool> connect(String id, {bool quietly = false}) async {
    if (state == LinkState.connecting || state == LinkState.linked) {
      return false;
    }
    // The state changes first: the end of the search below must not overwrite it.
    _show(() {
      state = LinkState.connecting;
      error = null;
    });
    await _scan?.cancel();
    _scan = null;
    BoardBle? board;
    try {
      final BoardLink link = await radio.connect(id);
      board = BoardBle(link);
      final BoardBle open = board;
      unawaited(link.closed.then((_) => _dropped(open)));
      final BoardStatus first = await open.status();
      if (_disposed) {
        await open.close();
        return false;
      }
      _board = open;
      _id = id;
      _changes = open.changes.listen((_) => _refresh());
      _pictures = open.pictures.listen((LedPicture p) => picture.value = p);
      _networks = open.networks.listen((BoardNetwork n) => _show(() => network = n));
      _show(() {
        status = first;
        savers = <String>[];
        network = null;
        state = LinkState.linked;
        note = null;
        found = <FoundBoard>[];
        searched = false;
        _restarting = false;
      });
      unawaited(_awake(true));
      unawaited(_remember(id));
      await open.askPicture();
      final List<Sport> list = await open.sports();
      final SharedPreferences prefs = await SharedPreferences.getInstance();
      _show(() {
        sports = list;
        savers = open.savers;
        _played = prefs.getStringList(_playedKey) ?? <String>[];
      });
      unawaited(_notePlayed());
      return true;
    } catch (e) {
      if (state == LinkState.linked) {
        // Linked, but the picture or the list did not come. The remote still works.
        _show(() => error = _words(e, 'The scoreboard did not answer.'));
        return true;
      }
      await board?.close();
      _show(() {
        state = LinkState.off;
        if (!quietly) {
          error = _words(e, 'Could not connect to the scoreboard.');
        }
      });
      return false;
    }
  }

  Future<void> _awake(bool on) async {
    try {
      await keepAwake?.call(enable: on);
    } catch (_) {
      // Then the screen goes off as it always does.
    }
  }

  Future<void> _remember(String id) async {
    final SharedPreferences prefs = await SharedPreferences.getInstance();
    await prefs.setString(_lastKey, id);
  }

  /// Reads the status again. Changes that come in while it reads lead to one more read.
  Future<void> _refresh() async {
    if (_reading) {
      _readAgain = true;
      return;
    }
    _reading = true;
    try {
      do {
        _readAgain = false;
        final BoardBle? board = _board;
        if (board == null) {
          return;
        }
        final BoardStatus next = await board.status();
        _show(() => status = next);
        unawaited(_notePlayed());
      } while (_readAgain);
    } on BoardException catch (_) {
      // The next change brings it.
    } finally {
      _reading = false;
    }
  }

  Future<void> _end(BoardBle board) async {
    await _changes?.cancel();
    await _pictures?.cancel();
    await _networks?.cancel();
    _changes = null;
    _pictures = null;
    _networks = null;
    await board.close();
  }

  void _dropped(BoardBle board) {
    if (_disposed || !identical(_board, board)) {
      return;
    }
    _board = null;
    unawaited(_end(board));
    unawaited(_awake(false));
    final bool back = _restarting;
    _show(() {
      state = LinkState.off;
      picture.value = null;
      if (back) {
        note = 'The scoreboard is starting with the new firmware.';
      } else {
        status = null;
        error = 'The Bluetooth connection was lost.';
      }
    });
    if (back) {
      unawaited(_comeBack());
    }
  }

  /// After an update: waits for the scoreboard to start, then connects again.
  Future<void> _comeBack() async {
    final String? id = _id;
    for (int i = 0; i < 3 && id != null && !_disposed; i++) {
      await Future<void>.delayed(restartTime);
      if (_disposed || state != LinkState.off || !_restarting) {
        return;
      }
      if (await connect(id, quietly: true)) {
        return;
      }
    }
    _show(() {
      _restarting = false;
      status = null;
      note = 'The scoreboard has the new firmware. Connect to it again.';
    });
  }

  Future<void> disconnect() async {
    final BoardBle? board = _board;
    _board = null;
    unawaited(_awake(false));
    _show(() {
      state = LinkState.off;
      status = null;
      picture.value = null;
      note = null;
      error = null;
    });
    if (board != null) {
      await _end(board);
    }
  }

  /// The Wi-Fi networks the scoreboard sees. Throws a [BoardException] when it cannot tell.
  Future<List<SeenNetwork>> look() async {
    final BoardBle? board = _board;
    if (board == null || updating) {
      throw const BoardException('The scoreboard is busy. Try again.');
    }
    return board.look();
  }

  /// Sends something to the game, such as `(BoardBle b) => b.tap(0)`.
  Future<void> play(Future<void> Function(BoardBle board) action) async {
    final BoardBle? board = _board;
    if (board == null || updating) {
      return;
    }
    try {
      await action(board);
      if (error != null) {
        clearError();
      }
    } on BoardException catch (e) {
      _show(() => error = e.message);
    }
  }

  /// Downloads [release] and installs it.
  Future<void> install(FirmwareRelease release) async {
    final BoardBle? board = _board;
    if (board == null || updating) {
      return;
    }
    _show(() {
      error = null;
      updateDone = null;
      updateStep = 'Downloading.';
    });
    try {
      final Uint8List image = await feed.download(release);
      _show(() {
        updateStep = 'Installing. Keep the app open and the scoreboard plugged in.';
        updateDone = 0;
      });
      await board.update(image, (double done) {
        // All of it is there: from now on the connection may end at any moment, and that is fine.
        _restarting = done >= 1;
        _show(() => updateDone = done);
      });
    } catch (e) {
      _restarting = false;
      _show(() => error = _words(e, 'The update did not finish. The old firmware is still there. Try again.'));
    }
    _show(() {
      updateStep = null;
      updateDone = null;
    });
  }

  @override
  void dispose() {
    _disposed = true;
    unawaited(_scan?.cancel());
    final BoardBle? board = _board;
    _board = null;
    if (board != null) {
      unawaited(_end(board));
    }
    unawaited(_awake(false));
    picture.dispose();
    super.dispose();
  }
}
