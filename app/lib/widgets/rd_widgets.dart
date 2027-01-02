import 'package:flutter/material.dart';

import '../theme/rd_theme.dart';

/// One-pixel horizontal rule.
class Hairline extends StatelessWidget {
  const Hairline({super.key});

  @override
  Widget build(BuildContext context) => Container(height: 1, color: RdColors.line);
}

/// Small uppercase monospace label.
class RdLabel extends StatelessWidget {
  const RdLabel(this.text, {super.key, this.color = RdColors.muted});

  final String text;
  final Color color;

  @override
  Widget build(BuildContext context) {
    return Text(
      text.toUpperCase(),
      maxLines: 1,
      overflow: TextOverflow.ellipsis,
      style: RdText.label.copyWith(color: color),
    );
  }
}

/// A label that can be tapped.
class RdAction extends StatelessWidget {
  const RdAction({super.key, required this.label, required this.onTap});

  final String label;
  final VoidCallback? onTap;

  @override
  Widget build(BuildContext context) {
    return InkWell(
      onTap: onTap,
      child: Padding(
        padding: const EdgeInsets.symmetric(horizontal: RdSpace.s1, vertical: 17),
        child: RdLabel(label, color: onTap == null ? RdColors.faint : RdColors.text),
      ),
    );
  }
}

/// The scoreboard's own mark: a display with two scores and the point between them, as in
/// site/favicon.svg.
class RdMark extends StatelessWidget {
  const RdMark({super.key, this.height = 14});

  final double height;

  @override
  Widget build(BuildContext context) =>
      CustomPaint(size: Size(height * 50 / 30, height), painter: const _MarkPainter());
}

class _MarkPainter extends CustomPainter {
  const _MarkPainter();

  @override
  void paint(Canvas canvas, Size size) {
    canvas.scale(size.width / 53, size.height / 33);
    final Paint fill = Paint()..color = RdColors.text;
    final Paint edge = Paint()
      ..color = RdColors.text
      ..style = PaintingStyle.stroke
      ..strokeWidth = 3;
    canvas.drawRect(const Rect.fromLTWH(1.5, 1.5, 50, 30), edge);
    canvas.drawRect(const Rect.fromLTWH(10.5, 9.5, 9, 14), fill);
    canvas.drawRect(const Rect.fromLTWH(33.5, 9.5, 9, 14), fill);
    canvas.drawRect(const Rect.fromLTWH(24.5, 14.5, 4, 4), fill);
  }

  @override
  bool shouldRepaint(_MarkPainter oldDelegate) => false;
}

/// Top bar: something on the left, something on the right, a rule below. While [busy], a progress
/// line takes the rule's place.
class RdTopBar extends StatelessWidget {
  const RdTopBar({super.key, required this.left, this.right, this.busy = false});

  final Widget left;
  final Widget? right;
  final bool busy;

  @override
  Widget build(BuildContext context) {
    final Widget? end = right;
    return Column(
      mainAxisSize: MainAxisSize.min,
      children: <Widget>[
        SizedBox(
          height: RdSpace.topBar,
          child: Padding(
            padding: const EdgeInsets.symmetric(horizontal: RdSpace.s5 - RdSpace.s1),
            child: Row(
              children: <Widget>[
                Expanded(child: Align(alignment: Alignment.centerLeft, child: left)),
                if (end != null) end,
              ],
            ),
          ),
        ),
        if (busy) const LinearProgressIndicator(minHeight: 1) else const Hairline(),
      ],
    );
  }
}

/// The mark and the name, on the left of the top bar.
class RdLockup extends StatelessWidget {
  const RdLockup({super.key});

  @override
  Widget build(BuildContext context) {
    return const Padding(
      padding: EdgeInsets.symmetric(horizontal: RdSpace.s1),
      child: Row(
        mainAxisSize: MainAxisSize.min,
        children: <Widget>[
          RdMark(),
          SizedBox(width: RdSpace.s3),
          Flexible(
            child: Text('SCOREBOARD', maxLines: 1, softWrap: false, overflow: TextOverflow.fade, style: RdText.lockup),
          ),
        ],
      ),
    );
  }
}

/// Page frame: top bar and a body that keeps to the reading column.
class RdPage extends StatelessWidget {
  const RdPage({super.key, required this.top, required this.children});

  final Widget top;
  final List<Widget> children;

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      backgroundColor: RdColors.bg,
      body: SafeArea(
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: <Widget>[
            top,
            Expanded(
              child: Align(
                alignment: Alignment.topLeft,
                child: ConstrainedBox(
                  constraints: const BoxConstraints(maxWidth: RdSpace.measure),
                  child: ListView(padding: const EdgeInsets.only(bottom: RdSpace.s7), children: children),
                ),
              ),
            ),
          ],
        ),
      ),
    );
  }
}

/// The one headline of a screen.
class RdHeadline extends StatelessWidget {
  const RdHeadline(this.text, {super.key});

  final String text;

  @override
  Widget build(BuildContext context) {
    return Padding(
      padding: const EdgeInsets.fromLTRB(RdSpace.s5, RdSpace.s7, RdSpace.s5, RdSpace.s5),
      child: Text(text, style: RdText.display),
    );
  }
}

/// A sentence inside the page margin.
class RdBody extends StatelessWidget {
  const RdBody(this.text, {super.key, this.color = RdColors.muted});

  final String text;
  final Color color;

  @override
  Widget build(BuildContext context) {
    return Padding(
      padding: const EdgeInsets.fromLTRB(RdSpace.s5, 0, RdSpace.s5, RdSpace.s5),
      child: Text(text, style: RdText.body.copyWith(color: color)),
    );
  }
}

/// A label 10 above a rule that runs edge to edge.
class RdSection extends StatelessWidget {
  const RdSection(this.text, {super.key, this.trailing});

  final String text;
  final String? trailing;

  @override
  Widget build(BuildContext context) {
    final String? end = trailing;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: <Widget>[
        Padding(
          padding: const EdgeInsets.fromLTRB(RdSpace.s5, RdSpace.s6, RdSpace.s5, 10),
          child: Row(
            mainAxisAlignment: MainAxisAlignment.spaceBetween,
            children: <Widget>[
              Flexible(child: RdLabel(text)),
              if (end != null) const SizedBox(width: RdSpace.s3),
              if (end != null) Flexible(child: RdLabel(end)),
            ],
          ),
        ),
        const Hairline(),
      ],
    );
  }
}

/// A numbered row that can be tapped. The [selected] one has a dot in place of the arrow.
class RdIndexRow extends StatelessWidget {
  const RdIndexRow({super.key, required this.index, required this.title, this.detail, this.selected = false, this.onTap});

  final int index;
  final String title;
  final String? detail;
  final bool selected;
  final VoidCallback? onTap;

  @override
  Widget build(BuildContext context) {
    final String? sub = detail;
    return Semantics(
      button: true,
      selected: selected,
      child: InkWell(
        onTap: onTap,
        child: Container(
          decoration: const BoxDecoration(border: Border(bottom: BorderSide(color: RdColors.line))),
          padding: const EdgeInsets.symmetric(horizontal: RdSpace.s5, vertical: RdSpace.s4),
          child: Row(
            children: <Widget>[
              SizedBox(width: 44, child: RdLabel(index.toString().padLeft(2, '0'))),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: <Widget>[
                    Text(title, style: RdText.row),
                    if (sub != null && sub.isNotEmpty) const SizedBox(height: RdSpace.s1),
                    if (sub != null && sub.isNotEmpty)
                      Text(sub, style: RdText.body.copyWith(color: RdColors.muted)),
                  ],
                ),
              ),
              const SizedBox(width: RdSpace.s3),
              if (selected)
                Container(
                  width: 6,
                  height: 6,
                  decoration: const BoxDecoration(color: RdColors.ok, shape: BoxShape.circle),
                )
              else
                const Icon(Icons.arrow_forward, size: 18, color: RdColors.muted),
            ],
          ),
        ),
      ),
    );
  }
}

/// A button with a one-pixel edge. [filled] is the main action of the screen.
class RdButton extends StatelessWidget {
  const RdButton({super.key, required this.label, required this.onPressed, this.filled = false});

  final String label;
  final VoidCallback? onPressed;
  final bool filled;

  @override
  Widget build(BuildContext context) {
    final bool enabled = onPressed != null;
    final Color edge = enabled ? RdColors.text : RdColors.faint;
    return Material(
      color: filled && enabled ? RdColors.text : Colors.transparent,
      shape: RoundedRectangleBorder(side: BorderSide(color: edge), borderRadius: BorderRadius.zero),
      child: InkWell(
        onTap: onPressed,
        child: Container(
          height: RdSpace.control,
          alignment: Alignment.center,
          padding: const EdgeInsets.symmetric(horizontal: RdSpace.s3),
          child: RdLabel(label, color: filled && enabled ? RdColors.bg : edge),
        ),
      ),
    );
  }
}

/// A line of text to type, under its name.
class RdField extends StatelessWidget {
  const RdField({
    super.key,
    required this.name,
    required this.controller,
    this.secret = false,
    this.autofocus = false,
    this.action,
    this.onSubmitted,
  });

  final String name;
  final TextEditingController controller;

  /// Shows dots instead of the letters.
  final bool secret;
  final bool autofocus;

  /// Something to tap, at the end of the line with the name.
  final Widget? action;
  final ValueChanged<String>? onSubmitted;

  @override
  Widget build(BuildContext context) {
    final Widget? end = action;
    const OutlineInputBorder edge =
        OutlineInputBorder(borderRadius: BorderRadius.zero, borderSide: BorderSide(color: RdColors.line));
    return Padding(
      padding: const EdgeInsets.fromLTRB(RdSpace.s5, RdSpace.s4, RdSpace.s5, 0),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: <Widget>[
          Row(children: <Widget>[Expanded(child: Text(name, style: RdText.row)), if (end != null) end]),
          const SizedBox(height: RdSpace.s2),
          Semantics(
            label: name,
            child: TextField(
              controller: controller,
              obscureText: secret,
              autofocus: autofocus,
              autocorrect: false,
              enableSuggestions: false,
              style: RdText.body,
              cursorColor: RdColors.text,
              onSubmitted: onSubmitted,
              decoration: const InputDecoration(
                isDense: true,
                contentPadding: EdgeInsets.symmetric(horizontal: RdSpace.s3, vertical: RdSpace.s3),
                enabledBorder: edge,
                focusedBorder: OutlineInputBorder(
                  borderRadius: BorderRadius.zero,
                  borderSide: BorderSide(color: RdColors.text),
                ),
              ),
            ),
          ),
        ],
      ),
    );
  }
}

/// Buttons of the same width, 12 apart.
class RdActions extends StatelessWidget {
  const RdActions({super.key, required this.children});

  final List<Widget> children;

  @override
  Widget build(BuildContext context) {
    return Padding(
      padding: const EdgeInsets.symmetric(horizontal: RdSpace.s5, vertical: RdSpace.s4),
      child: Row(
        children: <Widget>[
          for (int i = 0; i < children.length; i++) ...<Widget>[
            if (i > 0) const SizedBox(width: RdSpace.s3),
            Expanded(child: children[i]),
          ],
        ],
      ),
    );
  }
}

/// A setting with a few choices, under its name. The one that is set is filled.
class RdChoice extends StatelessWidget {
  const RdChoice({
    super.key,
    required this.name,
    required this.choices,
    required this.chosen,
    required this.onChosen,
    this.detail,
    this.action,
    this.perRow,
  });

  final String name;

  /// How many choices stand side by side. All of them when it is left out.
  final int? perRow;

  /// A label beside the name.
  final String? detail;

  /// Something to tap, at the end of the line with the name.
  final Widget? action;

  /// What each choice shows: a word, or a small drawing.
  final List<Widget Function(Color ink)> choices;
  final int chosen;
  final ValueChanged<int>? onChosen;

  /// Choices that are words.
  static List<Widget Function(Color ink)> words(List<String> texts) => <Widget Function(Color)>[
        for (final String text in texts) (Color ink) => RdLabel(text, color: ink),
      ];

  @override
  Widget build(BuildContext context) {
    final ValueChanged<int>? tell = onChosen;
    final String? more = detail;
    final Widget? end = action;
    final int across = perRow ?? choices.length;
    return Container(
      decoration: const BoxDecoration(border: Border(bottom: BorderSide(color: RdColors.line))),
      padding: const EdgeInsets.symmetric(horizontal: RdSpace.s5, vertical: RdSpace.s4),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: <Widget>[
          Row(
            children: <Widget>[
              Flexible(child: Text(name, style: RdText.row)),
              const SizedBox(width: RdSpace.s3),
              Expanded(child: more == null ? const SizedBox.shrink() : RdLabel(more)),
              if (end != null) end,
            ],
          ),
          const SizedBox(height: RdSpace.s3),
          for (int first = 0; first < choices.length; first += across)
            Row(
              children: <Widget>[
                for (int i = first; i < first + across; i++)
                  Expanded(child: i < choices.length ? _choice(i, tell) : const SizedBox.shrink()),
              ],
            ),
        ],
      ),
    );
  }

  Widget _choice(int i, ValueChanged<int>? tell) => Semantics(
        button: true,
        selected: i == chosen,
        label: '$name ${i + 1}',
        child: InkWell(
          onTap: tell == null || i == chosen ? null : () => tell(i),
          child: Container(
            height: RdSpace.control,
            alignment: Alignment.center,
            padding: const EdgeInsets.symmetric(horizontal: RdSpace.s1),
            decoration: BoxDecoration(
              color: i == chosen ? RdColors.text : null,
              border: Border.all(color: i == chosen ? RdColors.text : RdColors.line),
            ),
            child: choices[i](i == chosen ? RdColors.bg : RdColors.text),
          ),
        ),
      );
}

/// A strip for something that went wrong. A tap takes it away.
class RdAlert extends StatelessWidget {
  const RdAlert(this.message, {super.key, this.onTap});

  final String message;
  final VoidCallback? onTap;

  @override
  Widget build(BuildContext context) {
    return Semantics(
      liveRegion: true,
      child: InkWell(
        onTap: onTap,
        child: Container(
          width: double.infinity,
          padding: const EdgeInsets.symmetric(horizontal: RdSpace.s5, vertical: RdSpace.s3),
          decoration: const BoxDecoration(border: Border(top: BorderSide(color: RdColors.alert))),
          child: Text(message, style: RdText.body.copyWith(color: RdColors.alert)),
        ),
      ),
    );
  }
}

/// A question over the screen. Gives true for [yes].
Future<bool> askFirst(BuildContext context, {required String title, required String text, required String yes}) async {
  final bool? answer = await showDialog<bool>(
    context: context,
    builder: (BuildContext context) => Dialog(
      backgroundColor: RdColors.bg,
      surfaceTintColor: Colors.transparent,
      shape: const RoundedRectangleBorder(side: BorderSide(color: RdColors.line)),
      child: ConstrainedBox(
        constraints: const BoxConstraints(maxWidth: 400),
        child: Column(
          mainAxisSize: MainAxisSize.min,
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: <Widget>[
            Padding(
              padding: const EdgeInsets.fromLTRB(RdSpace.s5, 28, RdSpace.s5, RdSpace.s3),
              child: Text(title, style: RdText.title),
            ),
            RdBody(text),
            const Hairline(),
            RdActions(children: <Widget>[
              RdButton(label: 'Cancel', onPressed: () => Navigator.of(context).pop(false)),
              RdButton(label: yes, filled: true, onPressed: () => Navigator.of(context).pop(true)),
            ]),
          ],
        ),
      ),
    ),
  );
  return answer ?? false;
}

/// Opens [page] with a short cross-fade.
Future<void> openPage(BuildContext context, Widget page) {
  return Navigator.of(context).push<void>(
    PageRouteBuilder<void>(
      transitionDuration: const Duration(milliseconds: 160),
      reverseTransitionDuration: const Duration(milliseconds: 160),
      pageBuilder: (BuildContext context, Animation<double> animation, Animation<double> secondary) => page,
      transitionsBuilder: (
        BuildContext context,
        Animation<double> animation,
        Animation<double> secondary,
        Widget child,
      ) =>
          FadeTransition(opacity: animation, child: child),
    ),
  );
}
