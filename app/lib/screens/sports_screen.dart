import 'package:flutter/material.dart';

import '../board_controller.dart';
import '../services/board_ble.dart';
import '../widgets/rd_widgets.dart';

/// Every sport the scoreboard knows, in its own groups.
class SportsScreen extends StatelessWidget {
  const SportsScreen({super.key, required this.controller});

  final BoardController controller;

  Future<void> _choose(BuildContext context, Sport sport) async {
    if (controller.status?.inPlay ?? false) {
      final bool yes = await askFirst(
        context,
        title: 'Start ${sport.name}?',
        text: 'The game that is on now ends, and its score is gone.',
        yes: 'Start',
      );
      if (!yes || !context.mounted) {
        return;
      }
    }
    controller.play((BoardBle board) => board.select(sport.index));
    Navigator.of(context).pop();
  }

  @override
  Widget build(BuildContext context) {
    return ListenableBuilder(
      listenable: controller,
      builder: (BuildContext context, Widget? _) {
        final List<Widget> rows = <Widget>[];
        String group = '';
        for (final Sport sport in controller.sports) {
          if (sport.group != group) {
            group = sport.group;
            rows.add(RdSection(group));
          }
          rows.add(RdIndexRow(
            index: sport.index + 1,
            title: sport.name,
            detail: sport.note,
            selected: sport.index == controller.status?.sport,
            onTap: () => _choose(context, sport),
          ));
        }
        return RdPage(
          top: RdTopBar(left: RdAction(label: 'Back', onTap: () => Navigator.of(context).pop())),
          children: <Widget>[
            const RdHeadline('What are you playing?'),
            if (rows.isEmpty) const RdBody('The list of sports is on its way.'),
            ...rows,
          ],
        );
      },
    );
  }
}
