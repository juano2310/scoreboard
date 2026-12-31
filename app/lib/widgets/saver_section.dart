import 'package:flutter/material.dart';

import '../board_controller.dart';
import '../screens/network_screen.dart';
import '../services/board_ble.dart';
import '../theme/rd_theme.dart';
import 'rd_widgets.dart';

/// What the display shows while nobody plays.
class SaverSection extends StatelessWidget {
  const SaverSection({super.key, required this.controller, required this.saver});

  final BoardController controller;
  final SaverSettings saver;

  @override
  Widget build(BuildContext context) {
    final bool free = !controller.updating;
    final BoardNetwork? network = controller.network;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: <Widget>[
        RdSection('Screen saver', trailing: saver.on ? 'On now' : null),
        const SizedBox(height: RdSpace.s4),
        const RdBody('Starts when nobody has pressed a button for a while, and never while a clock runs. '
            'An unfinished game stays for an hour. Any button brings the game back, a wireless one too.'),
        const Hairline(),
        RdChoice(
          name: 'Show',
          perRow: 3,
          choices: RdChoice.words(controller.savers),
          chosen: saver.chosen,
          onChosen: free ? (int i) => controller.play((BoardBle b) => b.setSaver(i)) : null,
        ),
        RdChoice(
          name: 'Start after',
          choices: RdChoice.words(<String>[for (final int m in SaverSettings.waits) '$m min']),
          chosen: saver.wait,
          onChosen: free ? (int i) => controller.play((BoardBle b) => b.setSaverWait(i)) : null,
        ),
        RdChoice(
          name: 'Clock',
          choices: RdChoice.words(const <String>['12 hours', '24 hours']),
          chosen: saver.hours24 ? 1 : 0,
          onChosen: free
              ? (int i) => controller.play((BoardBle b) => b.setUnits(hours24: i == 1, celsius: saver.celsius))
              : null,
        ),
        RdChoice(
          name: 'Temperature',
          choices: RdChoice.words(const <String>['°F', '°C']),
          chosen: saver.celsius ? 1 : 0,
          onChosen: free
              ? (int i) => controller.play((BoardBle b) => b.setUnits(hours24: saver.hours24, celsius: i == 1))
              : null,
        ),
        if (network != null)
          RdIndexRow(
            index: 1,
            title: 'Wi-Fi and place',
            detail: network.state == NetworkState.works
                ? 'Time and weather for ${network.place}.'
                : 'For the clock and the weather. ${network.state.label}.',
            onTap: free ? () => openPage(context, NetworkScreen(controller: controller)) : null,
          ),
        RdActions(children: <Widget>[
          RdButton(
            label: 'Show it now',
            onPressed: free && !saver.on ? () => controller.play((BoardBle b) => b.showSaver()) : null,
          ),
        ]),
      ],
    );
  }
}
