import 'dart:typed_data';

/// The picture on the scoreboard's display: 64 by 32 lamps in up to 16 colours.
class LedPicture {
  const LedPicture(this.colors, this.lamps);

  static const int width = 64;
  static const int height = 32;

  /// The colours in it, as 0xRRGGBB.
  final List<int> colors;

  /// For each lamp, row by row, which of [colors] it has.
  final Uint8List lamps;

  int colorAt(int x, int y) => colors[lamps[y * width + x]];

  /// Unpacks what sb_pack in the firmware made (firmware/scoreboard/src/core/sb_core.h).
  static LedPicture unpack(Uint8List data) {
    if (data.isEmpty) {
      throw const FormatException('empty picture');
    }
    final int count = data[0];
    int at = 1 + count * 3;
    if (count == 0 || count > 16 || data.length < at) {
      throw const FormatException('bad colours');
    }
    final List<int> colors = <int>[
      for (int i = 0; i < count; i++) data[1 + i * 3] << 16 | data[2 + i * 3] << 8 | data[3 + i * 3],
    ];
    final Uint8List lamps = Uint8List(width * height);
    int lamp = 0;
    while (at < data.length) {
      final int color = data[at] >> 4;
      int run = (data[at] & 15) + 1;
      at++;
      if (run == 16) {
        if (at >= data.length) {
          throw const FormatException('cut short');
        }
        run += data[at++];
      }
      if (color >= count || lamp + run > lamps.length) {
        throw const FormatException('bad run');
      }
      lamps.fillRange(lamp, lamp + run, color);
      lamp += run;
    }
    if (lamp != lamps.length) {
      throw const FormatException('cut short');
    }
    return LedPicture(colors, lamps);
  }
}

/// Puts a picture back together from the pieces it arrives in: number, part, parts, data.
class PictureAssembler {
  int _number = -1;
  int _next = 0;
  final BytesBuilder _data = BytesBuilder();

  /// The whole packed picture when [piece] was the last one, otherwise null.
  Uint8List? add(Uint8List piece) {
    if (piece.length < 3) {
      return null;
    }
    final int number = piece[0];
    final int part = piece[1];
    final int parts = piece[2];
    if (part == 0) {
      _data.clear();
      _number = number;
      _next = 0;
    }
    if (number != _number || part != _next || part >= parts) {
      _number = -1; // a piece is missing: wait for the next picture
      return null;
    }
    _data.add(Uint8List.sublistView(piece, 3));
    _next++;
    if (_next < parts) {
      return null;
    }
    _number = -1;
    return _data.takeBytes();
  }
}
