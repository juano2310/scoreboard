import 'dart:convert';
import 'dart:ui' show Image;

import 'package:flutter/material.dart' hide Image;
import 'package:flutter/rendering.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:scoreboard/widgets/court.dart';

import 'fake_board.dart';

void main() {
  final List<String> sports = <String>[
    for (final String line in const LineSplitter().convert(utf8.decode(sample('sports.jsonl'))))
      (jsonDecode(line) as Map<String, Object?>)['n']! as String,
  ];

  test('every sport of the firmware has a drawing of its own', () {
    expect(sports.length, greaterThan(30));
    expect(<String>[for (final String s in sports) if (!CourtView.knows(s)) s], isEmpty);
    for (final String s in sports) {
      final Rect room = CourtPainter.of(s).bounds;
      expect(room.isFinite && room.width > 0 && room.height > 0, isTrue, reason: s);
    }
  });

  testWidgets('the drawings are all different, and a sport from newer firmware has one too', (WidgetTester tester) async {
    final Map<String, String> seen = <String, String>{};
    for (final String s in <String>[...sports, 'A new sport']) {
      await tester.pumpWidget(Center(child: SizedBox(width: 120, height: 60, child: CourtView(s))));
      final RenderRepaintBoundary box = tester.renderObject(
        find.descendant(of: find.byType(CourtView), matching: find.byType(RepaintBoundary)),
      );
      await tester.runAsync(() async {
        final Image picture = await box.toImage();
        final String bytes = base64Encode((await picture.toByteData())!.buffer.asUint8List());
        picture.dispose();
        expect(seen[bytes], isNull, reason: '$s looks like ${seen[bytes]}');
        seen[bytes] = s;
      });
    }
  });

  testWidgets('it is drawn line by line, and at once for who wants less motion', (WidgetTester tester) async {
    double drawn() => (tester.widget<CustomPaint>(
          find.descendant(of: find.byType(CourtView), matching: find.byType(CustomPaint)),
        ).painter! as CourtPainter).drawn.value;
    Widget view(String sport, {bool still = false}) => MediaQuery(
          data: MediaQueryData(disableAnimations: still),
          child: Center(child: SizedBox(width: 120, height: 60, child: CourtView(sport, draws: true))),
        );
    await tester.pumpWidget(view('Tennis'));
    await tester.pump(const Duration(milliseconds: 100));
    expect(drawn(), inExclusiveRange(0, 1));
    await tester.pumpAndSettle();
    expect(drawn(), 1);
    await tester.pumpWidget(view('Soccer'));
    expect(drawn(), 0);
    await tester.pumpWidget(view('Darts', still: true));
    expect(drawn(), 1);
    await tester.pumpAndSettle();
  });
}
