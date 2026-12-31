import 'package:flutter/material.dart';

import '../board_controller.dart';
import '../services/board_radio.dart';
import '../theme/rd_theme.dart';
import '../widgets/rd_widgets.dart';

/// Finds the scoreboard and connects to it.
class ConnectScreen extends StatelessWidget {
  const ConnectScreen({super.key, required this.controller});

  final BoardController controller;

  @override
  Widget build(BuildContext context) {
    final bool connecting = controller.state == LinkState.connecting;
    final bool searching = controller.state == LinkState.searching;
    final List<FoundBoard> found = controller.found;
    final String? note = controller.note;
    final String? error = controller.error;

    final String text;
    if (connecting) {
      text = 'Connecting. The first time, type the six digits on the scoreboard\u2019s display when you are asked for them.';
    } else if (note != null) {
      text = note;
    } else if (searching) {
      text = 'Looking for a scoreboard nearby.';
    } else if (controller.searched && found.isEmpty) {
      text = 'No scoreboard found. Check that it is on and nearby, and that no other phone is connected to it. '
          'Its firmware has to be 0.1.1 or newer.';
    } else {
      text = 'Keep score from your phone, choose the sport and update the firmware, over Bluetooth.';
    }

    return RdPage(
      top: RdTopBar(left: const RdLockup(), busy: connecting || searching),
      children: <Widget>[
        const RdHeadline('Take the score with you.'),
        RdBody(text),
        if (error != null) RdAlert(error, onTap: controller.clearError),
        if (found.isNotEmpty && !connecting) ...<Widget>[
          const RdSection('Found'),
          for (int i = 0; i < found.length; i++)
            RdIndexRow(
              index: i + 1,
              title: found[i].name,
              detail: found[i].signal == null ? null : '${found[i].signal} dBm',
              onTap: () => controller.connect(found[i].id),
            ),
        ],
        RdActions(children: <Widget>[
          RdButton(
            label: controller.searched || found.isNotEmpty ? 'Search again' : 'Find my scoreboard',
            filled: true,
            onPressed: connecting || searching ? null : controller.find,
          ),
        ]),
        const SizedBox(height: RdSpace.s5),
        const Padding(
          padding: EdgeInsets.symmetric(horizontal: RdSpace.s5),
          child: RdLabel('By Risso Design', color: RdColors.faint),
        ),
      ],
    );
  }
}
