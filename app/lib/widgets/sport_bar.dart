import 'package:flutter/material.dart';

import '../board_controller.dart';
import '../services/board_ble.dart';
import '../theme/rd_theme.dart';
import 'court.dart';
import 'rd_widgets.dart';

/// The sport that is on: its name, how it is set, and the way to another one. In the settings also its court.
class SportBar extends StatelessWidget {
  const SportBar({super.key, required this.controller, required this.onTap, this.court = false, this.low = false});

  final BoardController controller;
  final VoidCallback? onTap;

  /// With the drawing of its court.
  final bool court;

  /// For a screen that is not high: the name alone.
  final bool low;

  /// "QTR MIN 10", as the display's own menu says it.
  static String rules(BoardStatus? status) => <String>[
        for (final SportOption o in status?.options ?? const <SportOption>[])
          if (o.chosen < o.values.length) '${o.name} ${o.text(o.chosen)}',
      ].join('  /  ');

  @override
  Widget build(BuildContext context) {
    final Sport? sport = controller.sport;
    final String set = low ? '' : rules(controller.status);
    final Color ink = onTap == null ? RdColors.faint : RdColors.text;
    final bool narrow = MediaQuery.sizeOf(context).width < 360;
    return Semantics(
      button: true,
      label: sport == null ? 'Choose a sport' : '${sport.name}. Change the sport',
      excludeSemantics: true,
      onTap: onTap,
      child: InkWell(
        onTap: onTap,
        child: Padding(
          padding: EdgeInsets.symmetric(horizontal: RdSpace.s5, vertical: low ? RdSpace.s2 : RdSpace.s4),
          child: Row(
            children: <Widget>[
              if (court && sport != null) ...<Widget>[
                SizedBox(
                  width: low || narrow ? 56 : 84,
                  height: low ? 28 : 46,
                  child: CourtView(sport.name, color: ink, draws: true),
                ),
                SizedBox(width: narrow ? RdSpace.s3 : RdSpace.s4),
              ],
              Expanded(
                child: Column(
                  mainAxisSize: MainAxisSize.min,
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: <Widget>[
                    FittedBox(
                      fit: BoxFit.scaleDown,
                      child: Text(sport?.name ?? 'Choose a sport', style: RdText.row.copyWith(color: ink)),
                    ),
                    if (set.isNotEmpty) const SizedBox(height: RdSpace.s1),
                    if (set.isNotEmpty) RdLabel(set),
                  ],
                ),
              ),
              const SizedBox(width: RdSpace.s3),
              Container(
                height: low ? 32 : 40,
                alignment: Alignment.center,
                padding: const EdgeInsets.symmetric(horizontal: RdSpace.s3),
                decoration: BoxDecoration(border: Border.all(color: ink)),
                child: RdLabel('Change', color: ink),
              ),
            ],
          ),
        ),
      ),
    );
  }
}
