import 'package:flutter/material.dart';

import '../board_controller.dart';
import '../services/board_ble.dart';
import '../theme/rd_theme.dart';
import 'rd_widgets.dart';

/// The Zigbee buttons: add one, say which button of the scoreboard it stands for, remove it.
class WirelessSection extends StatelessWidget {
  const WirelessSection({super.key, required this.controller, required this.wireless});

  static const int joinTime = 60;

  /// As many as the firmware keeps (ZBL_MAX).
  static const int most = 6;

  final BoardController controller;
  final Wireless wireless;

  Future<void> _remove(BuildContext context, int index) async {
    final bool yes = await askFirst(
      context,
      title: 'Remove button ${wireless.buttons[index].address}?',
      text: 'Its presses no longer count. To use it again, add it again.',
      yes: 'Remove',
    );
    if (yes) {
      await controller.play((BoardBle b) => b.forgetButton(index));
    }
  }

  static String? _detail(WirelessButton button, bool last) {
    final int? battery = button.battery;
    final List<String> parts = <String>[
      if (last) 'Pressed last',
      if (battery != null) 'Battery $battery %',
    ];
    return parts.isEmpty ? null : parts.join(', ');
  }

  @override
  Widget build(BuildContext context) {
    final bool free = !controller.updating;
    final bool open = wireless.joinSeconds > 0;
    final List<WirelessButton> buttons = wireless.buttons;

    final String text;
    if (open) {
      text = 'Now hold the reset button of the Zigbee button for 5 seconds, until its light flashes. '
          'On a Sonoff SNZB-01 it is under the back cover.';
    } else if (buttons.isEmpty) {
      text = 'Give each player a Zigbee button. One press scores, two quick presses take a point '
          'off again, and a long press starts a new game. So does any press when the game is over.';
    } else {
      text = 'Press a button to see which one it is.';
    }

    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: <Widget>[
        const RdSection('Wireless buttons'),
        const SizedBox(height: RdSpace.s4),
        RdBody(text),
        if (buttons.isNotEmpty) const Hairline(),
        for (int i = 0; i < buttons.length; i++)
          RdChoice(
            name: 'Button ${buttons[i].address}',
            detail: _detail(buttons[i], wireless.presses > 0 && wireless.last == i),
            action: RdAction(label: 'Remove', onTap: free ? () => _remove(context, i) : null),
            choices: RdChoice.words(<String>[for (final ButtonRole role in ButtonRole.values) role.label]),
            chosen: buttons[i].role.index,
            onChosen: free
                ? (int role) => controller.play((BoardBle b) => b.setButtonRole(i, ButtonRole.values[role]))
                : null,
          ),
        RdActions(children: <Widget>[
          if (open)
            RdButton(
              label: 'Stop, ${wireless.joinSeconds} s left',
              onPressed: free ? () => controller.play((BoardBle b) => b.letButtonIn(0)) : null,
            )
          else
            RdButton(
              label: buttons.length < most ? 'Add a button' : 'No room for more',
              onPressed: free && buttons.length < most
                  ? () => controller.play((BoardBle b) => b.letButtonIn(joinTime))
                  : null,
            ),
        ]),
      ],
    );
  }
}
