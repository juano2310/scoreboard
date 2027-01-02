import 'package:flutter/material.dart';

import '../board_controller.dart';
import '../services/board_ble.dart';
import '../theme/rd_theme.dart';
import '../widgets/firmware_section.dart';
import '../widgets/rd_widgets.dart';
import '../widgets/saver_section.dart';
import '../widgets/sport_bar.dart';
import '../widgets/wireless_section.dart';
import 'sports_screen.dart';

/// What the scoreboard's own menu has, the firmware, and the connection.
class SettingsScreen extends StatelessWidget {
  const SettingsScreen({super.key, required this.controller});

  final BoardController controller;

  Future<void> _newGame(BuildContext context) async {
    if (controller.status?.inPlay ?? false) {
      final bool yes = await askFirst(
        context,
        title: 'New game?',
        text: 'The score goes back to zero. Holding a side button in the app or on the scoreboard takes that back.',
        yes: 'New game',
      );
      if (!yes || !context.mounted) {
        return;
      }
    }
    controller.play((BoardBle board) => board.newGame());
    Navigator.of(context).pop();
  }

  static Widget _swatch(TeamColors pair, Color ink) {
    Widget half(int color) => Container(
          width: 16,
          height: 16,
          decoration: BoxDecoration(color: Color(0xFF000000 | color), border: Border.all(color: ink)),
        );
    return Row(
      mainAxisSize: MainAxisSize.min,
      children: <Widget>[half(pair.first), const SizedBox(width: RdSpace.s1), half(pair.second)],
    );
  }

  @override
  Widget build(BuildContext context) {
    return ListenableBuilder(
      listenable: controller,
      builder: (BuildContext context, Widget? _) {
        final BoardStatus? status = controller.status;
        final String? error = controller.error;
        if (status == null) {
          return const Scaffold(backgroundColor: RdColors.bg);
        }
        final bool free = !controller.updating;
        final Wireless? wireless = status.wireless;
        final SaverSettings? saver = status.saver;
        return RdPage(
          top: RdTopBar(left: RdAction(label: 'Back', onTap: () => Navigator.of(context).pop())),
          children: <Widget>[
            const RdHeadline('Settings.'),
            if (error != null) RdAlert(error, onTap: controller.clearError),
            const RdSection('Game'),
            SportBar(
              controller: controller,
              court: true,
              onTap: free ? () => openPage(context, SportsScreen(controller: controller)) : null,
            ),
            const Hairline(),
            for (int k = 0; k < status.options.length; k++)
              RdChoice(
                name: _plain(status.options[k].name),
                choices: RdChoice.words(<String>[
                  for (int i = 0; i < status.options[k].values.length; i++) status.options[k].text(i),
                ]),
                chosen: status.options[k].chosen,
                onChosen: free ? (int i) => controller.play((BoardBle b) => b.setOption(k, i)) : null,
              ),
            RdActions(children: <Widget>[
              RdButton(
                label: 'Swap sides',
                onPressed: free ? () => controller.play((BoardBle b) => b.swapSides()) : null,
              ),
              if (status.canEndPeriod)
                RdButton(
                  label: 'End period',
                  onPressed: free ? () => controller.play((BoardBle b) => b.endPeriod()) : null,
                ),
              RdButton(label: 'New game', onPressed: free ? () => _newGame(context) : null),
            ]),
            const RdSection('Display'),
            RdChoice(
              name: 'Brightness',
              choices: RdChoice.words(const <String>['1', '2', '3', '4']),
              chosen: status.brightness,
              onChosen: free ? (int i) => controller.play((BoardBle b) => b.setBrightness(i)) : null,
            ),
            if (status.palette.isNotEmpty)
              RdChoice(
                name: 'Colors',
                perRow: 4,
                choices: <Widget Function(Color)>[
                  for (final TeamColors pair in status.palette) (Color ink) => _swatch(pair, ink),
                ],
                chosen: status.colors,
                onChosen: free ? (int i) => controller.play((BoardBle b) => b.setColors(i)) : null,
              ),
            if (saver != null && controller.savers.isNotEmpty) SaverSection(controller: controller, saver: saver),
            if (wireless != null) WirelessSection(controller: controller, wireless: wireless),
            FirmwareSection(controller: controller, status: status),
            RdSection('Connection', trailing: status.hasButtons ? 'Buttons found' : 'No buttons found'),
            if (!status.hasButtons)
              const Padding(
                padding: EdgeInsets.only(top: RdSpace.s4),
                child: RdBody('The button board does not answer. This remote works without it. '
                    'To use the buttons, check the 4-pin cable.'),
              ),
            RdActions(children: <Widget>[
              RdButton(label: 'Disconnect', onPressed: free ? controller.disconnect : null),
            ]),
          ],
        );
      },
    );
  }

  /// "HALF MIN" on the display is "Half min" here.
  static String _plain(String name) =>
      name.isEmpty ? name : name[0].toUpperCase() + name.substring(1).toLowerCase();
}
