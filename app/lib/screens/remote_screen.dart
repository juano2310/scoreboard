import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../board_controller.dart';
import '../services/board_ble.dart';
import '../theme/rd_theme.dart';
import '../widgets/led_view.dart';
import '../widgets/rd_widgets.dart';
import 'settings_screen.dart';
import 'sports_screen.dart';

/// The scoreboard in the hand: its display, and its three buttons made large.
class RemoteScreen extends StatelessWidget {
  const RemoteScreen({super.key, required this.controller});

  final BoardController controller;

  void _tap(int button) {
    HapticFeedback.lightImpact();
    controller.play((BoardBle board) => board.tap(button));
  }

  void _hold(int button) {
    HapticFeedback.mediumImpact();
    controller.play((BoardBle board) => board.hold(button));
  }

  Widget _side(BoardStatus status, int side) {
    final int button = side == 0 ? BoardButton.left : BoardButton.right;
    return ButtonPad(
      key: ValueKey<String>(side == 0 ? 'left' : 'right'),
      name: side == 0 ? 'Left' : 'Right',
      does: status.key(button),
      hold: status.inMenu ? '' : 'Hold to undo',
      edge: status.inMenu ? RdColors.text : Color(0xFF000000 | status.sideColor(side)),
      onTap: () => _tap(button),
      onHold: () => _hold(button),
    );
  }

  Widget _bar(BoardStatus status) {
    return ButtonPad(
      key: const ValueKey<String>('bar'),
      name: 'Bar',
      does: status.key(BoardButton.bar),
      hold: status.inMenu ? 'Hold to leave' : 'Hold for menu',
      onTap: () => _tap(BoardButton.bar),
      onHold: () => _hold(BoardButton.bar),
    );
  }

  @override
  Widget build(BuildContext context) {
    final BoardStatus? status = controller.status;
    final String? error = controller.error;
    if (status == null) {
      return const Scaffold(backgroundColor: RdColors.bg);
    }
    final Widget display = Padding(
      padding: const EdgeInsets.all(RdSpace.s4),
      child: Center(child: LedView(picture: controller.picture)),
    );
    final Widget sport = InkWell(
      key: const ValueKey<String>('sport'),
      onTap: () => openPage(context, SportsScreen(controller: controller)),
      child: Padding(
        padding: const EdgeInsets.symmetric(horizontal: RdSpace.s5, vertical: RdSpace.s3),
        child: Row(
          children: <Widget>[
            Expanded(
              child: Text(
                controller.sport?.name ?? 'Choose a sport',
                style: RdText.row,
                maxLines: 1,
                overflow: TextOverflow.ellipsis,
              ),
            ),
            const SizedBox(width: RdSpace.s3),
            const RdLabel('Change'),
          ],
        ),
      ),
    );

    return Scaffold(
      backgroundColor: RdColors.bg,
      body: SafeArea(
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: <Widget>[
            RdTopBar(
              left: const RdLockup(),
              right: RdAction(
                label: 'Settings',
                onTap: () => openPage(context, SettingsScreen(controller: controller)),
              ),
            ),
            Expanded(
              child: LayoutBuilder(
                builder: (BuildContext context, BoxConstraints box) {
                  if (box.maxWidth > box.maxHeight) {
                    // Laid out as the scoreboard is: a button on each side, the bar in the middle.
                    return Row(
                      crossAxisAlignment: CrossAxisAlignment.stretch,
                      children: <Widget>[
                        Expanded(child: _side(status, 0)),
                        Container(width: 1, color: RdColors.line),
                        Expanded(
                          flex: 2,
                          child: Column(
                            crossAxisAlignment: CrossAxisAlignment.stretch,
                            children: <Widget>[
                              Expanded(child: display),
                              const Hairline(),
                              sport,
                              const Hairline(),
                              SizedBox(height: 80, child: _bar(status)),
                            ],
                          ),
                        ),
                        Container(width: 1, color: RdColors.line),
                        Expanded(child: _side(status, 1)),
                      ],
                    );
                  }
                  return Column(
                    crossAxisAlignment: CrossAxisAlignment.stretch,
                    children: <Widget>[
                      Flexible(child: display),
                      const Hairline(),
                      sport,
                      const Hairline(),
                      Expanded(
                        child: Row(
                          crossAxisAlignment: CrossAxisAlignment.stretch,
                          children: <Widget>[
                            Expanded(child: _side(status, 0)),
                            Container(width: 1, color: RdColors.line),
                            Expanded(child: _side(status, 1)),
                          ],
                        ),
                      ),
                      const Hairline(),
                      SizedBox(height: 104, child: _bar(status)),
                    ],
                  );
                },
              ),
            ),
            if (error != null) RdAlert(error, onTap: controller.clearError),
          ],
        ),
      ),
    );
  }
}

/// One of the scoreboard's buttons. It says what a press does at this moment, as the scoreboard
/// tells it.
class ButtonPad extends StatelessWidget {
  const ButtonPad({
    super.key,
    required this.name,
    required this.does,
    required this.hold,
    required this.onTap,
    required this.onHold,
    this.edge,
  });

  final String name;
  final String does;
  final String hold;

  /// The team's colour, along the top.
  final Color? edge;
  final VoidCallback onTap;
  final VoidCallback onHold;

  @override
  Widget build(BuildContext context) {
    final Color? color = edge;
    return Semantics(
      button: true,
      label: does.isEmpty ? name : '$name, $does',
      excludeSemantics: true,
      onTap: onTap,
      onLongPress: onHold,
      child: InkWell(
        onTap: onTap,
        onLongPress: onHold,
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: <Widget>[
            if (color != null) Container(height: 3, color: color),
            Expanded(
              child: Padding(
                padding: const EdgeInsets.all(RdSpace.s3),
                child: FittedBox(
                  fit: BoxFit.scaleDown,
                  child: Column(
                    mainAxisSize: MainAxisSize.min,
                    children: <Widget>[
                      Text(does, style: RdText.title.copyWith(color: color)),
                      if (hold.isNotEmpty) const SizedBox(height: RdSpace.s2),
                      if (hold.isNotEmpty) RdLabel(hold),
                    ],
                  ),
                ),
              ),
            ),
          ],
        ),
      ),
    );
  }
}
