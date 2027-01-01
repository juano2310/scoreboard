import 'dart:math' as math;

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../board_controller.dart';
import '../services/board_ble.dart';
import '../theme/rd_theme.dart';
import '../widgets/court.dart';
import '../widgets/rd_widgets.dart';

/// Every sport the scoreboard knows, as the courts they are played on. A tap picks one and shows its rules;
/// only the button below them starts it.
class SportsScreen extends StatefulWidget {
  const SportsScreen({super.key, required this.controller});

  final BoardController controller;

  @override
  State<SportsScreen> createState() => _SportsScreenState();
}

class _SportsScreenState extends State<SportsScreen> {
  /// The width from which the picked sport has a place beside the others, instead of below them.
  static const double _wide = 700;
  static const Duration _slow = Duration(milliseconds: 260);

  final ScrollController _scroll = ScrollController();
  final GlobalKey _view = GlobalKey();
  final Map<String, GlobalKey> _groups = <String, GlobalKey>{};
  final Map<String, GlobalKey> _tabs = <String, GlobalKey>{};

  /// Where a tile is, by its section and the number of its sport.
  final Map<(String, int), GlobalKey> _tiles = <(String, int), GlobalKey>{};
  Sport? _picked;
  (String, int)? _at;
  double _height = 0;
  String? _group;
  bool _jumping = false;

  // Fixed when the page opens, so that nothing moves under the finger.
  late final List<Sport> _lately = widget.controller.playedLately;

  @override
  void dispose() {
    _scroll.dispose();
    super.dispose();
  }

  void _pick(Sport sport, (String, int) tile) {
    HapticFeedback.selectionClick();
    setState(() {
      _picked = sport;
      _at = tile;
    });
    WidgetsBinding.instance.addPostFrameCallback((_) {
      _show(ScrollPositionAlignmentPolicy.keepVisibleAtEnd, _slow);
      _show(ScrollPositionAlignmentPolicy.keepVisibleAtStart, _slow);
    });
  }

  /// Scrolls as far as it takes to see the picked tile whole.
  void _show(ScrollPositionAlignmentPolicy edge, Duration time) {
    final BuildContext? at = _tiles[_at]?.currentContext;
    if (at != null && at.mounted) {
      Scrollable.ensureVisible(at, alignmentPolicy: edge, duration: time, curve: Curves.easeOutCubic);
    }
  }

  void _start(Sport sport) {
    HapticFeedback.mediumImpact();
    widget.controller.play((BoardBle board) => board.select(sport.index));
    Navigator.of(context).pop();
  }

  Future<void> _jump(String group) async {
    final BuildContext? to = _groups[group]?.currentContext;
    if (to == null) {
      return;
    }
    _jumping = true;
    _mark(group);
    await Scrollable.ensureVisible(to, duration: _slow, curve: Curves.easeInOutCubic);
    _jumping = false;
  }

  /// The tab of the section that is at the top.
  void _follow() {
    final RenderObject? view = _view.currentContext?.findRenderObject();
    if (_jumping || view is! RenderBox) {
      return;
    }
    String? now;
    for (final MapEntry<String, GlobalKey> g in _groups.entries) {
      final RenderObject? box = g.value.currentContext?.findRenderObject();
      if (box is RenderBox && (now == null || box.localToGlobal(Offset.zero, ancestor: view).dy < view.size.height / 3)) {
        now = g.key;
      }
    }
    if (now != null) {
      _mark(now);
    }
  }

  void _mark(String group) {
    if (group == _group) {
      return;
    }
    setState(() => _group = group);
    final BuildContext? tab = _tabs[group]?.currentContext;
    if (tab != null) {
      Scrollable.ensureVisible(tab, alignment: 0.5, duration: _slow, curve: Curves.easeOutCubic);
    }
  }

  Widget _tile(String section, Sport sport) {
    final (String, int) at = (section, sport.index);
    return SportTile(
      key: _tiles.putIfAbsent(at, GlobalKey.new),
      sport: sport,
      picked: sport.index == _picked?.index,
      on: sport.index == widget.controller.status?.sport,
      onTap: () => _pick(sport, at),
    );
  }

  /// Rows of tiles with a hairline between them.
  List<Widget> _grid(String section, List<Sport> sports, int across) => <Widget>[
        for (int first = 0; first < sports.length; first += across) ...<Widget>[
          IntrinsicHeight(
            child: Row(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: <Widget>[
                for (int i = first; i < first + across; i++) ...<Widget>[
                  if (i > first) Container(width: 1, color: i <= sports.length ? RdColors.line : null),
                  Expanded(child: i < sports.length ? _tile(section, sports[i]) : const SizedBox.shrink()),
                ],
              ],
            ),
          ),
          const Hairline(),
        ],
      ];

  Widget _index(Map<String, List<Sport>> groups) => LayoutBuilder(
        builder: (BuildContext context, BoxConstraints box) {
          final int across = math.max(2, box.maxWidth ~/ 190);
          if (box.maxHeight != _height) {
            // What opens below pushes the picked tile up, and does not cover it.
            _height = box.maxHeight;
            WidgetsBinding.instance.addPostFrameCallback(
              (_) => _show(ScrollPositionAlignmentPolicy.keepVisibleAtEnd, Duration.zero),
            );
          }
          return NotificationListener<ScrollUpdateNotification>(
            onNotification: (ScrollUpdateNotification n) {
              if (n.metrics.axis == Axis.vertical) {
                _follow();
              }
              return false;
            },
            child: SingleChildScrollView(
              key: _view,
              controller: _scroll,
              padding: const EdgeInsets.only(bottom: RdSpace.s7),
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.stretch,
                children: <Widget>[
                  const RdHeadline('What are you playing?'),
                  if (groups.isEmpty) const RdBody('The list of sports is on its way.'),
                  if (_lately.isNotEmpty) ...<Widget>[
                    const RdSection('Played lately'),
                    ..._grid('', _lately.take(across).toList(), across),
                  ],
                  for (final MapEntry<String, List<Sport>> g in groups.entries) ...<Widget>[
                    RdSection(g.key, key: _groups.putIfAbsent(g.key, GlobalKey.new), trailing: '${g.value.length}'),
                    ..._grid(g.key, g.value, across),
                  ],
                ],
              ),
            ),
          );
        },
      );

  Widget _tabBar(Iterable<String> groups) => SingleChildScrollView(
        scrollDirection: Axis.horizontal,
        padding: const EdgeInsets.symmetric(horizontal: RdSpace.s5 - RdSpace.s3),
        child: Row(
          children: <Widget>[
            for (final String group in groups)
              Semantics(
                button: true,
                selected: group == (_group ?? groups.first),
                child: InkWell(
                  key: _tabs.putIfAbsent(group, GlobalKey.new),
                  onTap: () => _jump(group),
                  child: Container(
                    height: 46,
                    alignment: Alignment.center,
                    margin: const EdgeInsets.symmetric(horizontal: RdSpace.s3),
                    decoration: BoxDecoration(
                      border: Border(
                        top: const BorderSide(color: Colors.transparent, width: 2),
                        bottom: BorderSide(
                          color: group == (_group ?? groups.first) ? RdColors.text : Colors.transparent,
                          width: 2,
                        ),
                      ),
                    ),
                    child: RdLabel(group, color: group == (_group ?? groups.first) ? RdColors.text : RdColors.muted),
                  ),
                ),
              ),
          ],
        ),
      );

  @override
  Widget build(BuildContext context) {
    return ListenableBuilder(
      listenable: widget.controller,
      builder: (BuildContext context, Widget? _) {
        final Map<String, List<Sport>> groups = <String, List<Sport>>{};
        for (final Sport sport in widget.controller.sports) {
          groups.putIfAbsent(sport.group, () => <Sport>[]).add(sport);
        }
        final Sport? picked = _picked;
        final BoardStatus? status = widget.controller.status;
        Widget stage(Sport sport, {required bool tall, required bool roomy}) => SportStage(
              sport: sport,
              on: sport.index == status?.sport,
              ends: status?.inPlay ?? false,
              tall: tall,
              roomy: roomy,
              onStart: picked == null ? null : () => _start(sport),
            );

        return Scaffold(
          backgroundColor: RdColors.bg,
          body: SafeArea(
            child: LayoutBuilder(
              builder: (BuildContext context, BoxConstraints box) {
                final bool wide = box.maxWidth >= _wide;
                final Sport? beside = picked ?? widget.controller.sport;
                return Column(
                  crossAxisAlignment: CrossAxisAlignment.stretch,
                  children: <Widget>[
                    RdTopBar(left: RdAction(label: 'Back', onTap: () => Navigator.of(context).pop())),
                    if (groups.isNotEmpty) ...<Widget>[_tabBar(groups.keys), const Hairline()],
                    Expanded(
                      child: Row(
                        crossAxisAlignment: CrossAxisAlignment.stretch,
                        children: <Widget>[
                          Expanded(child: _index(groups)),
                          if (wide && beside != null) ...<Widget>[
                            Container(width: 1, color: RdColors.line),
                            SizedBox(
                              width: math.min(420, box.maxWidth * 0.38),
                              child: stage(beside, tall: true, roomy: box.maxHeight >= 480),
                            ),
                          ],
                        ],
                      ),
                    ),
                    if (!wide)
                      AnimatedSize(
                        duration: _slow,
                        curve: Curves.easeOutCubic,
                        alignment: Alignment.topCenter,
                        child: picked == null
                            ? const SizedBox(width: double.infinity)
                            : ConstrainedBox(
                                constraints: BoxConstraints(maxHeight: box.maxHeight * 0.55),
                                child: stage(picked, tall: false, roomy: box.maxWidth >= 360),
                              ),
                      ),
                  ],
                );
              },
            ),
          ),
        );
      },
    );
  }
}

/// One sport among the others. The [picked] one is light, the one that is [on] the scoreboard says so.
class SportTile extends StatelessWidget {
  const SportTile({super.key, required this.sport, required this.picked, required this.on, required this.onTap});

  final Sport sport;
  final bool picked;
  final bool on;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final Color ink = picked ? RdColors.bg : RdColors.text;
    return Semantics(
      button: true,
      selected: picked,
      label: on ? '${sport.name}, on the scoreboard now' : sport.name,
      excludeSemantics: true,
      onTap: onTap,
      child: Material(
        color: picked ? RdColors.text : RdColors.bg,
        child: InkWell(
          onTap: onTap,
          hoverColor: picked ? Colors.transparent : RdColors.surface,
          child: Padding(
            padding: const EdgeInsets.fromLTRB(RdSpace.s5, RdSpace.s5, RdSpace.s5, RdSpace.s4),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: <Widget>[
                AspectRatio(aspectRatio: 1.9, child: CourtView(sport.name, color: ink)),
                const SizedBox(height: RdSpace.s4),
                Row(
                  children: <Widget>[
                    Expanded(
                      child: FittedBox(
                        fit: BoxFit.scaleDown,
                        alignment: Alignment.centerLeft,
                        child: Text(sport.name, style: RdText.row.copyWith(fontSize: 17, color: ink)),
                      ),
                    ),
                    if (on) ...<Widget>[
                      const SizedBox(width: RdSpace.s2),
                      Container(
                        width: 6,
                        height: 6,
                        decoration: const BoxDecoration(color: RdColors.ok, shape: BoxShape.circle),
                      ),
                    ],
                  ],
                ),
              ],
            ),
          ),
        ),
      ),
    );
  }
}

/// The picked sport: its court drawn large, how it is scored, and the button that starts it.
class SportStage extends StatelessWidget {
  const SportStage({
    super.key,
    required this.sport,
    required this.on,
    required this.ends,
    required this.tall,
    required this.roomy,
    required this.onStart,
  });

  final Sport sport;

  /// It is on the scoreboard now.
  final bool on;

  /// Starting it throws a score away.
  final bool ends;

  /// Beside the others, with the whole height. Otherwise below them, and low.
  final bool tall;

  /// There is a place for the drawing. Otherwise the words go first: its tile shows it too.
  final bool roomy;

  /// Null while nothing is picked, and this is only what is on now.
  final VoidCallback? onStart;

  @override
  Widget build(BuildContext context) {
    final Widget words = Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: <Widget>[
        Text(sport.name, style: RdText.title.copyWith(fontSize: tall ? 30 : 22)),
        if (sport.note.isNotEmpty) const SizedBox(height: RdSpace.s2),
        if (sport.note.isNotEmpty) Text(sport.note, style: RdText.body.copyWith(color: RdColors.muted, height: 1.4)),
      ],
    );
    final Widget start = Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: <Widget>[
        if (ends) ...<Widget>[
          Text(
            'This ends the game and its score.',
            style: RdText.body.copyWith(color: RdColors.alert, height: 1.4),
          ),
          const SizedBox(height: RdSpace.s3),
        ],
        RdButton(label: on ? 'Start again' : 'Start ${sport.name}', filled: true, onPressed: onStart),
      ],
    );
    final Widget state = RdLabel(on ? 'On the scoreboard now' : 'Up next', color: on ? RdColors.ok : RdColors.muted);

    if (tall) {
      return Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: <Widget>[
          Expanded(
            child: SingleChildScrollView(
              padding: const EdgeInsets.all(RdSpace.s5),
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: <Widget>[
                  state,
                  SizedBox(height: roomy ? RdSpace.s5 : RdSpace.s3),
                  if (roomy) AspectRatio(aspectRatio: 1.7, child: CourtView(sport.name, stroke: 1.5, draws: true)),
                  if (roomy) const SizedBox(height: RdSpace.s5),
                  words,
                ],
              ),
            ),
          ),
          if (onStart != null) const Hairline(),
          if (onStart != null) Padding(padding: const EdgeInsets.all(RdSpace.s5), child: start),
        ],
      );
    }
    return Container(
      decoration: const BoxDecoration(
        color: RdColors.surface,
        border: Border(top: BorderSide(color: RdColors.text)),
      ),
      padding: const EdgeInsets.fromLTRB(RdSpace.s5, RdSpace.s4, RdSpace.s5, RdSpace.s5),
      child: Column(
        mainAxisSize: MainAxisSize.min,
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: <Widget>[
          Flexible(
            child: SingleChildScrollView(
              child: Row(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: <Widget>[
                  if (roomy)
                    Padding(
                      padding: const EdgeInsets.only(top: RdSpace.s1, right: RdSpace.s4),
                      child: SizedBox(width: 108, height: 64, child: CourtView(sport.name, draws: true)),
                    ),
                  Expanded(child: words),
                ],
              ),
            ),
          ),
          const SizedBox(height: RdSpace.s4),
          start,
        ],
      ),
    );
  }
}
