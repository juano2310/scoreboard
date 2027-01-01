import 'dart:math' as math;
import 'dart:ui' show PathMetric;

import 'package:flutter/material.dart';

import '../theme/rd_theme.dart';

/// Where a sport is played, seen from above: its court, its table or its dial, in hairlines.
///
/// Courts and fields have their real measures; only a ball field is cut short. A sport that came with newer firmware, and has no drawing
/// here yet, gets the mark of the scoreboard.
class CourtView extends StatefulWidget {
  const CourtView(this.sport, {super.key, this.color = RdColors.text, this.stroke = 1.25, this.draws = false});

  /// The name, as the scoreboard tells it.
  final String sport;
  final Color color;

  /// How wide the lines are, whatever the size of the drawing.
  final double stroke;

  /// The lines are drawn one stroke after the other when the sport changes.
  final bool draws;

  /// Whether this sport has a drawing of its own.
  static bool knows(String sport) => _courts.containsKey(sport);

  @override
  State<CourtView> createState() => _CourtViewState();
}

class _CourtViewState extends State<CourtView> with SingleTickerProviderStateMixin {
  late final AnimationController _pen =
      AnimationController(vsync: this, duration: const Duration(milliseconds: 620), value: widget.draws ? 0 : 1);
  bool _started = false;

  void _draw() {
    if (!widget.draws || MediaQuery.disableAnimationsOf(context)) {
      _pen.value = 1;
    } else {
      _pen.forward(from: 0);
    }
  }

  @override
  void didChangeDependencies() {
    super.didChangeDependencies();
    if (!_started) {
      _started = true;
      _draw();
    }
  }

  @override
  void didUpdateWidget(CourtView old) {
    super.didUpdateWidget(old);
    if (old.sport != widget.sport) {
      _draw();
    }
  }

  @override
  void dispose() {
    _pen.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    return ExcludeSemantics(
      child: RepaintBoundary(
        child: CustomPaint(
          size: Size.infinite,
          painter: CourtPainter(sport: widget.sport, color: widget.color, stroke: widget.stroke, drawn: _pen),
        ),
      ),
    );
  }
}

class CourtPainter extends CustomPainter {
  CourtPainter({required this.sport, required this.color, required this.stroke, required this.drawn})
      : super(repaint: drawn);

  final String sport;
  final Color color;
  final double stroke;

  /// 0 to 1: how much of it is drawn.
  final Animation<double> drawn;

  static final Map<String, CourtPen> _made = <String, CourtPen>{};

  /// The drawing in the sport's own measures. It is made once.
  static CourtPen of(String sport) => _made.putIfAbsent(sport, () {
        final CourtPen pen = CourtPen();
        (_courts[sport] ?? _mark)(pen);
        return pen;
      });

  @override
  void paint(Canvas canvas, Size size) {
    final CourtPen pen = of(sport);
    final Rect room = pen.bounds;
    final double scale = math.min((size.width - stroke) / room.width, (size.height - stroke) / room.height);
    if (scale <= 0) {
      return;
    }
    final Matrix4 fit = Matrix4.identity()
      ..translateByDouble(size.width / 2, size.height / 2, 0, 1)
      ..scaleByDouble(scale, scale, 1, 1)
      ..translateByDouble(-room.center.dx, -room.center.dy, 0, 1);
    final double t = Curves.easeInOutCubic.transform(drawn.value);
    final double late = ((drawn.value - 0.55) / 0.45).clamp(0, 1);

    Paint fill(double alpha) => Paint()..color = color.withValues(alpha: alpha * late);
    Paint line(double alpha) => Paint()
      ..color = color.withValues(alpha: alpha)
      ..style = PaintingStyle.stroke
      ..strokeWidth = stroke;

    canvas.drawPath(pen.shade.transform(fit.storage), fill(0.16));
    canvas.drawPath(_part(pen.fine.transform(fit.storage), t), line(0.45));
    canvas.drawPath(_part(pen.lines.transform(fit.storage), t), line(1));
    canvas.drawPath(pen.solid.transform(fit.storage), fill(1));
  }

  static Path _part(Path whole, double t) {
    if (t >= 1) {
      return whole;
    }
    final Path part = Path();
    for (final PathMetric m in whole.computeMetrics()) {
      part.addPath(m.extractPath(0, m.length * t), Offset.zero);
    }
    return part;
  }

  @override
  bool shouldRepaint(CourtPainter old) => old.sport != sport || old.color != color || old.stroke != stroke;
}

/// Collects a drawing: main lines, finer ones, areas that are filled and areas with a tint.
class CourtPen {
  final Path lines = Path();
  final Path fine = Path();
  final Path solid = Path();
  final Path shade = Path();

  /// How far it reaches. Measured along the lines: the bounds a path gives can be too large where it is round.
  late final Rect bounds = () {
    double left = double.infinity, top = double.infinity, right = -double.infinity, bottom = -double.infinity;
    for (final Path p in <Path>[lines, fine, solid, shade]) {
      for (final PathMetric m in p.computeMetrics()) {
        for (int i = 0; i <= 96; i++) {
          final Offset at = m.getTangentForOffset(m.length * i / 96)!.position;
          left = math.min(left, at.dx);
          right = math.max(right, at.dx);
          top = math.min(top, at.dy);
          bottom = math.max(bottom, at.dy);
        }
      }
    }
    return Rect.fromLTRB(left, top, right, bottom);
  }();

  Path _on(bool thin) => thin ? fine : lines;

  void line(double x1, double y1, double x2, double y2, {bool thin = false}) => _on(thin)
    ..moveTo(x1, y1)
    ..lineTo(x2, y2);

  void dashes(double x1, double y1, double x2, double y2, double dash, {bool thin = true}) {
    final double length = math.sqrt((x2 - x1) * (x2 - x1) + (y2 - y1) * (y2 - y1));
    final int n = math.max(1, (length / dash / 2).round());
    for (int i = 0; i < n; i++) {
      final double a = (i + 0.25) / n;
      final double b = (i + 0.75) / n;
      line(x1 + (x2 - x1) * a, y1 + (y2 - y1) * a, x1 + (x2 - x1) * b, y1 + (y2 - y1) * b, thin: thin);
    }
  }

  void box(double x, double y, double w, double h, {bool thin = false}) => _on(thin).addRect(Rect.fromLTWH(x, y, w, h));

  void round(double x, double y, double w, double h, double r, {bool thin = false}) =>
      _on(thin).addRRect(RRect.fromRectAndRadius(Rect.fromLTWH(x, y, w, h), Radius.circular(r)));

  void circle(double x, double y, double r, {bool thin = false}) =>
      _on(thin).addOval(Rect.fromCircle(center: Offset(x, y), radius: r));

  /// From one angle to another, in degrees. 0 is to the right, and they go round clockwise.
  void arc(double x, double y, double r, double from, double to, {bool thin = false}) => _on(thin)
      .addArc(Rect.fromCircle(center: Offset(x, y), radius: r), from * math.pi / 180, (to - from) * math.pi / 180);

  void dot(double x, double y, double r) => solid.addOval(Rect.fromCircle(center: Offset(x, y), radius: r));
  void block(double x, double y, double w, double h) => solid.addRect(Rect.fromLTWH(x, y, w, h));
  void tint(double x, double y, double w, double h) => shade.addRect(Rect.fromLTWH(x, y, w, h));

  /// A net from side to side, with its posts.
  void net(double x, double top, double bottom, double post) {
    line(x, top, x, bottom);
    dot(x, top, post);
    dot(x, bottom, post);
  }

  /// Draws one half, and the other one as its mirror image. [length] is the length of the whole.
  void halves(double length, void Function(CourtPen half) draw) {
    final CourtPen half = CourtPen();
    draw(half);
    final Matrix4 turn = Matrix4.identity()
      ..translateByDouble(length, 0, 0, 1)
      ..scaleByDouble(-1, 1, 1, 1);
    for (final (Path to, Path from) in <(Path, Path)>[
      (lines, half.lines),
      (fine, half.fine),
      (solid, half.solid),
      (shade, half.shade),
    ]) {
      to.addPath(from, Offset.zero);
      to.addPath(from.transform(turn.storage), Offset.zero);
    }
  }

  /// The area in front of a goal on the left: a quarter circle around each post, and the line between them.
  void goalArea(double top, double bottom, double r, {bool dashed = false, bool tinted = false}) {
    final Path p = Path()
      ..moveTo(0, top - r)
      ..arcToPoint(Offset(r, top), radius: Radius.circular(r))
      ..lineTo(r, bottom)
      ..arcToPoint(Offset(0, bottom + r), radius: Radius.circular(r));
    if (tinted) {
      shade.addPath(Path.from(p)..close(), Offset.zero);
    }
    if (!dashed) {
      lines.addPath(p, Offset.zero);
      return;
    }
    for (final PathMetric m in p.computeMetrics()) {
      final int n = (m.length / 2.4).round();
      for (int i = 0; i < n; i++) {
        fine.addPath(m.extractPath(m.length * (i + 0.2) / n, m.length * (i + 0.8) / n), Offset.zero);
      }
    }
  }
}

void _mark(CourtPen p) {
  p.box(0, 0, 50, 30);
  p.block(9, 8, 9, 14);
  p.block(32, 8, 9, 14);
  p.block(23, 13, 4, 4);
}

/// A ball field, seen with home plate below. [fence], [base] and [dirt] are distances in feet.
void _diamond(CourtPen p, {required double fence, required double base, required double pitcher, required bool grass}) {
  const double s = math.sqrt1_2;
  final double side = fence * s;
  p.lines
    ..moveTo(0, 0)
    ..lineTo(-side, -side)
    ..arcToPoint(Offset(side, -side), radius: Radius.circular(fence))
    ..close();
  // the edge of the infield is a circle around the pitcher
  final double r = base * 1.055;
  final double at = (pitcher + math.sqrt(2 * r * r - pitcher * pitcher)) / 2;
  final Path dirt = Path()
    ..moveTo(-at, -at)
    ..arcToPoint(Offset(at, -at), radius: Radius.circular(r));
  p.fine.addPath(dirt, Offset.zero);
  p.shade.addPath(
      Path.from(dirt)
        ..lineTo(0, 0)
        ..close(),
      Offset.zero);
  final double b = base * s;
  if (grass) {
    p.lines
      ..moveTo(b, -b)
      ..lineTo(0, -2 * b)
      ..lineTo(-b, -b);
  }
  final double bag = fence / 34;
  for (final Offset o in <Offset>[Offset(b, -b), Offset(0, -2 * b), Offset(-b, -b)]) {
    p.solid.addPolygon(<Offset>[
      o + Offset(0, -bag),
      o + Offset(bag, 0),
      o + Offset(0, bag),
      o + Offset(-bag, 0),
    ], true);
  }
  p.circle(0, -pitcher, grass ? fence / 36 : fence / 15);
}

/// A dial with a mark every [step] degrees.
void _dial(CourtPen p, double x, double y, double r, {double step = 30}) {
  p.circle(x, y, r);
  for (double a = 0; a < 360; a += step) {
    final double c = math.cos(a * math.pi / 180);
    final double s = math.sin(a * math.pi / 180);
    p.line(x + c * r * 0.82, y + s * r * 0.82, x + c * r * 0.93, y + s * r * 0.93, thin: true);
  }
}

final Map<String, void Function(CourtPen p)> _courts = <String, void Function(CourtPen)>{
  // ---- racket and net, in metres
  'Table tennis': (CourtPen p) {
    p.box(0, 0, 2.74, 1.525);
    p.line(0, 0.7625, 2.74, 0.7625, thin: true);
    p.net(1.37, -0.15, 1.675, 0.03);
  },
  'Badminton': (CourtPen p) {
    p.box(0, 0, 13.4, 6.1);
    p.halves(13.4, (CourtPen h) {
      h.line(0, 0.46, 6.7, 0.46, thin: true);
      h.line(0, 5.64, 6.7, 5.64, thin: true);
      h.line(0.76, 0, 0.76, 6.1, thin: true);
      h.line(4.72, 0, 4.72, 6.1);
      h.line(0, 3.05, 4.72, 3.05);
    });
    p.net(6.7, -0.4, 6.5, 0.14);
  },
  'Pickleball': (CourtPen p) {
    p.box(0, 0, 13.41, 6.1);
    p.tint(4.575, 0, 4.26, 6.1);
    p.halves(13.41, (CourtPen h) {
      h.line(4.575, 0, 4.575, 6.1);
      h.line(0, 3.05, 4.575, 3.05);
    });
    p.net(6.705, -0.4, 6.5, 0.14);
  },
  'Volleyball': (CourtPen p) {
    p.box(0, 0, 18, 9);
    p.halves(18, (CourtPen h) {
      h.line(6, 0, 6, 9);
      h.dashes(6, -1.2, 6, 0, 0.3);
      h.dashes(6, 9, 6, 10.2, 0.3);
    });
    p.net(9, -1, 10, 0.2);
  },
  'Beach volleyball': (CourtPen p) {
    p.box(0, 0, 16, 8);
    final math.Random sand = math.Random(4);
    for (int x = 0; x < 16; x++) {
      for (int y = 0; y < 8; y++) {
        if ((x + y).isEven && x != 7 && x != 8) {
          p.dot(x + 0.5 + (sand.nextDouble() - 0.5) * 0.7, y + 0.5 + (sand.nextDouble() - 0.5) * 0.7, 0.07);
        }
      }
    }
    p.net(8, -0.9, 8.9, 0.18);
  },
  'Squash': (CourtPen p) {
    p.box(0, 0, 9.75, 6.4);
    p.block(-0.22, 0, 0.22, 6.4);
    p.line(5.49, 0, 5.49, 6.4);
    p.line(5.49, 3.2, 9.75, 3.2);
    p.box(5.49, 0, 1.6, 1.6);
    p.box(5.49, 4.8, 1.6, 1.6);
  },
  'Racquetball': (CourtPen p) {
    p.box(0, 0, 12.19, 6.1);
    p.block(-0.22, 0, 0.22, 6.1);
    p.tint(4.57, 0, 1.53, 6.1);
    p.line(4.57, 0, 4.57, 6.1);
    p.line(6.1, 0, 6.1, 6.1);
    p.line(4.57, 0.46, 6.1, 0.46, thin: true);
    p.line(4.57, 5.64, 6.1, 5.64, thin: true);
    p.dashes(7.62, 0, 7.62, 6.1, 0.3);
  },
  'Tennis': (CourtPen p) {
    p.box(0, 0, 23.77, 10.97);
    p.halves(23.77, (CourtPen h) {
      h.line(0, 1.37, 11.885, 1.37);
      h.line(0, 9.6, 11.885, 9.6);
      h.line(5.485, 1.37, 5.485, 9.6);
      h.line(5.485, 5.485, 11.885, 5.485);
      h.line(0, 5.485, 0.5, 5.485);
    });
    p.net(11.885, -0.91, 11.88, 0.25);
  },
  'Padel': (CourtPen p) {
    p.box(0, 0, 20, 10);
    p.halves(20, (CourtPen h) {
      h.block(-0.3, -0.3, 0.3, 10.6); // the glass
      h.block(0, -0.3, 4, 0.3);
      h.block(0, 10, 4, 0.3);
      h.line(3.05, 0, 3.05, 10);
      h.line(3.05, 5, 10, 5);
    });
    p.net(10, 0, 10, 0.2);
  },

  // ---- goals and clocks, in metres, the American ones in yards
  'Soccer': (CourtPen p) {
    p.box(0, 0, 105, 68);
    p.line(52.5, 0, 52.5, 68);
    p.circle(52.5, 34, 9.15);
    p.dot(52.5, 34, 0.9);
    p.halves(105, (CourtPen h) {
      h.box(0, 13.84, 16.5, 40.32);
      h.box(0, 24.84, 5.5, 18.32, thin: true);
      h.box(-2.4, 30.34, 2.4, 7.32);
      h.arc(11, 34, 9.15, -53, 53);
      h.dot(11, 34, 0.7);
      h.arc(0, 0, 2.5, 0, 90, thin: true);
      h.arc(0, 68, 2.5, -90, 0, thin: true);
    });
  },
  'Futsal': (CourtPen p) {
    p.box(0, 0, 40, 20);
    p.line(20, 0, 20, 20);
    p.circle(20, 10, 3);
    p.halves(40, (CourtPen h) {
      h.goalArea(8.5, 11.5, 6);
      h.box(-1, 8.5, 1, 3);
      h.dot(6, 10, 0.3);
      h.dot(10, 10, 0.3);
    });
  },
  'Basketball': (CourtPen p) {
    p.box(0, 0, 28, 15);
    p.line(14, 0, 14, 15);
    p.circle(14, 7.5, 1.8);
    p.halves(28, (CourtPen h) {
      h.box(0, 5.05, 5.8, 4.9);
      h.arc(5.8, 7.5, 1.8, -90, 90);
      h.lines
        ..moveTo(0, 0.9)
        ..lineTo(2.99, 0.9)
        ..arcToPoint(const Offset(2.99, 14.1), radius: const Radius.circular(6.75))
        ..lineTo(0, 14.1);
      h.line(1.2, 6.6, 1.2, 8.4, thin: true);
      h.circle(1.65, 7.5, 0.4);
    });
  },
  '3x3 basketball': (CourtPen p) {
    p.box(0, 0, 15, 11);
    p.box(5.05, 0, 4.9, 5.8);
    p.arc(7.5, 5.8, 1.8, 0, 180);
    p.lines
      ..moveTo(0.9, 0)
      ..lineTo(0.9, 2.99)
      ..arcToPoint(const Offset(14.1, 2.99), radius: const Radius.circular(6.75), clockwise: false)
      ..lineTo(14.1, 0);
    p.line(6.6, 1.2, 8.4, 1.2, thin: true);
    p.circle(7.5, 1.65, 0.4);
  },
  'Handball': (CourtPen p) {
    p.box(0, 0, 40, 20);
    p.line(20, 0, 20, 20);
    p.halves(40, (CourtPen h) {
      h.goalArea(8.5, 11.5, 6, tinted: true);
      h.goalArea(8.5, 11.5, 8.4, dashed: true);
      h.box(-1, 8.5, 1, 3);
      h.line(7, 9.5, 7, 10.5);
    });
  },
  'Ice hockey': (CourtPen p) {
    p.round(0, 0, 60, 30, 8.5);
    p.line(30, 0, 30, 30);
    p.circle(30, 15, 4.5);
    p.dot(30, 15, 0.5);
    p.halves(60, (CourtPen h) {
      h.line(4, 1.29, 4, 28.71, thin: true);
      h.line(22.86, 0, 22.86, 30);
      h.arc(4, 15, 1.83, -90, 90);
      for (final double y in <double>[8, 22]) {
        h.circle(10, y, 4.5);
        h.dot(10, y, 0.5);
        h.dot(20.8, y, 0.4);
      }
    });
  },
  'Field hockey': (CourtPen p) {
    p.box(0, 0, 91.4, 55);
    p.line(45.7, 0, 45.7, 55);
    p.halves(91.4, (CourtPen h) {
      h.goalArea(25.67, 29.33, 14.63);
      h.goalArea(25.67, 29.33, 19.63, dashed: true);
      h.line(22.9, 0, 22.9, 55, thin: true);
      h.box(-1.8, 25.67, 1.8, 3.66);
      h.dot(6.4, 27.5, 0.6);
    });
  },
  'Water polo': (CourtPen p) {
    p.box(0, 0, 30, 20);
    void wave(double x, {required bool thin}) {
      final Path w = thin ? p.fine : p.lines;
      w.moveTo(x, 0);
      for (int i = 0; i < 8; i++) {
        final double side = i.isEven ? 1.1 : -1.1;
        w.quadraticBezierTo(x + side, i * 2.5 + 1.25, x, (i + 1) * 2.5);
      }
    }

    wave(15, thin: false);
    for (final double x in <double>[6, 24]) {
      wave(x, thin: true);
    }
    p.halves(30, (CourtPen h) {
      h.box(-1, 8.5, 1, 3);
      h.dashes(2, 0, 2, 20, 0.5);
    });
  },
  'Rugby': (CourtPen p) {
    p.box(0, 0, 120, 70);
    p.line(60, 0, 60, 70);
    p.halves(120, (CourtPen h) {
      h.tint(0, 0, 10, 70);
      h.line(10, 0, 10, 70);
      h.line(32, 0, 32, 70);
      h.dashes(50, 0, 50, 70, 2.5);
      h.dashes(15, 5, 60, 5, 2.5);
      h.dashes(15, 65, 60, 65, 2.5);
      h.line(7.5, 32.2, 12.5, 32.2);
      h.line(7.5, 37.8, 12.5, 37.8);
    });
  },
  'American football': (CourtPen p) {
    p.box(0, 0, 120, 53.3);
    p.line(60, 0, 60, 53.3);
    p.halves(120, (CourtPen h) {
      h.tint(0, 0, 10, 53.3);
      h.line(10, 0, 10, 53.3);
      for (double x = 20; x < 60; x += 10) {
        h.line(x, 0, x, 53.3, thin: true);
      }
      for (double x = 12; x < 60; x += 2) {
        h.line(x, 22.6, x, 24.2, thin: true);
        h.line(x, 29.1, x, 30.7, thin: true);
      }
    });
  },
  'Lacrosse': (CourtPen p) {
    p.box(0, 0, 110, 60);
    p.line(55, 0, 55, 60);
    p.halves(110, (CourtPen h) {
      h.line(35, 0, 35, 60);
      h.line(0, 10, 35, 10, thin: true);
      h.line(0, 50, 35, 50, thin: true);
      h.circle(15, 30, 3);
      h.solid.addPolygon(const <Offset>[Offset(15, 28.6), Offset(15, 31.4), Offset(12.9, 30)], true);
      h.line(45, 10, 55, 10, thin: true);
      h.line(45, 50, 55, 50, thin: true);
    });
    p.dot(55, 30, 0.9);
  },
  'Netball': (CourtPen p) {
    p.box(0, 0, 30.5, 15.25);
    p.circle(15.25, 7.625, 0.6);
    p.halves(30.5, (CourtPen h) {
      h.line(10.17, 0, 10.17, 15.25);
      h.arc(0, 7.625, 4.9, -90, 90);
      h.dot(0.25, 7.625, 0.35);
    });
  },
  'Ultimate': (CourtPen p) {
    p.box(0, 0, 100, 37);
    p.halves(100, (CourtPen h) {
      h.tint(0, 0, 18, 37);
      h.line(18, 0, 18, 37);
      h.line(34.5, 18.5, 37.5, 18.5);
      h.line(36, 17, 36, 20);
    });
    p.circle(50, 18.5, 5); // the disc, larger than it is
    p.circle(50, 18.5, 3.6, thin: true);
  },

  // ---- bat and ball, in feet
  'Baseball': (CourtPen p) => _diamond(p, fence: 262, base: 90, pitcher: 60.5, grass: true),
  'Softball': (CourtPen p) => _diamond(p, fence: 128, base: 60, pitcher: 43, grass: false),
  'Kickball': (CourtPen p) {
    p.lines.addPolygon(const <Offset>[Offset(0, 0), Offset(42.4, -42.4), Offset(0, -84.8), Offset(-42.4, -42.4)], true);
    for (final Offset o in const <Offset>[Offset(42.4, -42.4), Offset(0, -84.8), Offset(-42.4, -42.4), Offset.zero]) {
      p.solid.addRect(Rect.fromCenter(center: o, width: 7, height: 7));
    }
    p.circle(0, -42.4, 12); // the ball, larger than it is
    p.arc(-7, -42.4, 9.5, -50, 50, thin: true);
    p.arc(7, -42.4, 9.5, 130, 230, thin: true);
  },

  // ---- bar and yard
  'Foosball': (CourtPen p) {
    p.box(0, 0, 120, 68);
    p.halves(120, (CourtPen h) => h.box(-3, 24, 3, 20));
    const List<int> men = <int>[1, 2, 3, 5, 5, 3, 2, 1];
    for (int i = 0; i < men.length; i++) {
      final double x = 7.5 + 15 * i;
      final bool left = i == 0 || i == 1 || i == 3 || i == 5;
      p.line(x, -7, x, 75, thin: true);
      for (int k = 0; k < men[i]; k++) {
        final double y = 68 * (k + 1) / (men[i] + 1);
        if (left) {
          p.block(x - 2, y - 4, 4, 8);
        } else {
          p.box(x - 2, y - 4, 4, 8);
        }
      }
    }
  },
  'Air hockey': (CourtPen p) {
    p.round(0, 0, 200, 100, 12);
    p.line(100, 0, 100, 100);
    p.circle(100, 50, 15);
    p.halves(200, (CourtPen h) {
      h.arc(0, 50, 26, -90, 90);
      h.block(-3, 35, 4, 30);
      h.circle(44, 50, 8);
      h.circle(44, 50, 3.4);
    });
    p.dot(122, 30, 5);
  },
  'Cornhole': (CourtPen p) {
    p.box(0, 0, 48, 24); // inches
    p.box(1.2, 1.2, 45.6, 21.6, thin: true);
    p.circle(39, 12, 3);
    void bag(double x, double y, double turn, {required bool full}) {
      final Path b = (Path()..addRRect(RRect.fromRectAndRadius(const Rect.fromLTWH(-3, -3, 6, 6), const Radius.circular(0.7))))
          .transform((Matrix4.identity()
                ..translateByDouble(x, y, 0, 1)
                ..rotateZ(turn))
              .storage);
      (full ? p.solid : p.lines).addPath(b, Offset.zero);
    }

    bag(28, 8, 0.35, full: true);
    bag(20, 16, -0.5, full: false);
    bag(9, 9, 0.9, full: true);
  },
  'Bocce': (CourtPen p) {
    p.box(0, 0, 24, 11); // the middle of the lane
    p.line(3.4, 0, 3.4, 11, thin: true);
    p.line(20.6, 0, 20.6, 11, thin: true);
    p.dot(15, 5.2, 0.5);
    p.dot(12.3, 3.5, 1.1);
    p.dot(13.2, 7.9, 1.1);
    p.circle(17.4, 4.1, 1.1);
    p.circle(16.4, 7.6, 1.1);
    p.circle(8.4, 5.9, 1.1);
  },
  'Pool': (CourtPen p) {
    p.box(0, 0, 100, 50);
    p.round(-5, -5, 110, 60, 5);
    p.line(25, 0, 25, 50, thin: true);
    for (final double x in <double>[0, 50, 100]) {
      p.dot(x, 0, 2.6);
      p.dot(x, 50, 2.6);
    }
    p.circle(25, 25, 1.9);
    for (int row = 0; row < 5; row++) {
      for (int k = 0; k <= row; k++) {
        p.dot(72 + row * 3.5, 25 + (k - row / 2) * 4.1, 1.75);
      }
    }
  },
  'Darts': (CourtPen p) {
    p.circle(0, 0, 225); // millimetres
    p.circle(0, 0, 170);
    p.circle(0, 0, 162, thin: true);
    p.circle(0, 0, 107);
    p.circle(0, 0, 99, thin: true);
    p.circle(0, 0, 16);
    p.dot(0, 0, 7);
    for (int i = 0; i < 20; i++) {
      final double a = (i * 18 + 9) * math.pi / 180;
      p.line(16 * math.cos(a), 16 * math.sin(a), 170 * math.cos(a), 170 * math.sin(a), thin: true);
      if (i.isEven) {
        p.shade
          ..moveTo(0, 0)
          ..arcTo(Rect.fromCircle(center: Offset.zero, radius: 170), a, 18 * math.pi / 180, false)
          ..close();
      }
    }
  },

  // ---- table and clock
  'Chess clock': (CourtPen p) {
    p.round(0, 8, 100, 42, 3);
    p.block(16, 4.5, 20, 3.5); // pressed
    p.box(64, 0, 20, 8);
    _dial(p, 27, 29, 15);
    _dial(p, 73, 29, 15);
    p.line(27, 29, 27, 18.5);
    p.line(27, 29, 33.5, 32.5);
    p.line(73, 29, 73, 18.5);
    p.line(73, 29, 65, 25);
  },
  'First to': (CourtPen p) {
    p.block(0, 0, 24, 24);
    p.block(36, 0, 24, 24);
    p.box(72, 0, 24, 24);
  },
  'Counter': (CourtPen p) {
    for (final double x in <double>[0, 52]) {
      p.box(x, 0, 42, 42);
      p.line(x + 21, 11, x + 21, 31);
      p.line(x + 11, 21, x + 31, 21);
    }
  },
  'Countdown': (CourtPen p) {
    _dial(p, 0, 0, 25);
    p.block(-3.5, -31, 7, 4);
    p.solid
      ..moveTo(0, 0)
      ..arcTo(Rect.fromCircle(center: Offset.zero, radius: 17), -math.pi / 2, math.pi * 0.7, false)
      ..close();
  },
};
