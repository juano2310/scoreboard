import 'dart:typed_data';

import 'package:flutter_test/flutter_test.dart';
import 'package:scoreboard/services/picture.dart';

import 'fake_board.dart';

void main() {
  test('a picture packed by the firmware unpacks to the same lamps', () {
    final LedPicture picture = LedPicture.unpack(sample('picture.packed'));
    final Uint8List rgb = sample('picture.rgb');
    for (int y = 0; y < LedPicture.height; y++) {
      for (int x = 0; x < LedPicture.width; x++) {
        final int at = (y * LedPicture.width + x) * 3;
        expect(picture.colorAt(x, y), rgb[at] << 16 | rgb[at + 1] << 8 | rgb[at + 2], reason: 'lamp $x, $y');
      }
    }
  });

  test('a damaged picture is refused, not drawn', () {
    final Uint8List whole = sample('picture.packed');
    for (final Uint8List bad in <Uint8List>[
      Uint8List(0),
      Uint8List.fromList(<int>[0]),
      Uint8List.fromList(<int>[40, 1, 2, 3]),
      whole.sublist(0, whole.length - 3),
      Uint8List.fromList(<int>[...whole, 0x0F, 0xFF]),
    ]) {
      expect(() => LedPicture.unpack(bad), throwsFormatException);
    }
  });

  test('pieces are put together, and a picture with a gap is left out', () {
    final PictureAssembler assembler = PictureAssembler();
    Uint8List piece(List<int> bytes) => Uint8List.fromList(bytes);
    expect(assembler.add(piece(<int>[1, 0, 2, 10, 11])), isNull);
    expect(assembler.add(piece(<int>[1, 1, 2, 12])), <int>[10, 11, 12]);
    expect(assembler.add(piece(<int>[2, 0, 3, 1])), isNull);
    expect(assembler.add(piece(<int>[2, 2, 3, 3])), isNull); // the middle one is missing
    expect(assembler.add(piece(<int>[3, 0, 1, 9])), <int>[9]);
    expect(assembler.add(piece(<int>[4, 1, 2, 9])), isNull); // came in halfway
    expect(assembler.add(piece(<int>[5])), isNull);
  });
}
