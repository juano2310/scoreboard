import 'dart:math' as math;
import 'dart:ui' show PointMode;

import 'package:flutter/foundation.dart';
import 'package:flutter/material.dart';

import '../services/picture.dart';
import '../theme/rd_theme.dart';

/// The scoreboard's display, lamp by lamp, as it is at this moment.
class LedView extends StatelessWidget {
  const LedView({super.key, required this.picture});

  final ValueListenable<LedPicture?> picture;

  @override
  Widget build(BuildContext context) {
    return AspectRatio(
      aspectRatio: LedPicture.width / LedPicture.height,
      child: Semantics(
        label: 'What the display shows',
        image: true,
        child: RepaintBoundary(child: CustomPaint(painter: LedPainter(picture), size: Size.infinite)),
      ),
    );
  }
}

class LedPainter extends CustomPainter {
  LedPainter(this.picture) : super(repaint: picture);

  final ValueListenable<LedPicture?> picture;

  @override
  void paint(Canvas canvas, Size size) {
    final double step = math.min(size.width / LedPicture.width, size.height / LedPicture.height);
    final Offset corner = Offset(
      (size.width - step * LedPicture.width) / 2 + step / 2,
      (size.height - step * LedPicture.height) / 2 + step / 2,
    );
    final LedPicture? now = picture.value;
    final int count = now == null ? 1 : now.colors.length;
    final List<List<Offset>> lamps = List<List<Offset>>.generate(count, (int _) => <Offset>[]);
    for (int y = 0; y < LedPicture.height; y++) {
      for (int x = 0; x < LedPicture.width; x++) {
        lamps[now == null ? 0 : now.lamps[y * LedPicture.width + x]].add(corner + Offset(x * step, y * step));
      }
    }
    final Paint paint = Paint()
      ..strokeWidth = step * 0.74
      ..strokeCap = StrokeCap.round;
    for (int i = 0; i < count; i++) {
      final int color = now == null ? 0 : now.colors[i];
      paint.color = color == 0 ? RdColors.lampOff : Color(0xFF000000 | color);
      canvas.drawPoints(PointMode.points, lamps[i], paint);
    }
  }

  @override
  bool shouldRepaint(LedPainter oldDelegate) => oldDelegate.picture != picture;
}
