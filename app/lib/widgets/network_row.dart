import 'package:flutter/material.dart';

import '../services/board_ble.dart';
import '../theme/rd_theme.dart';
import 'rd_widgets.dart';

/// A Wi-Fi network in the list. Below the one that is [open] stands what it takes to join it.
class NetworkRow extends StatelessWidget {
  const NetworkRow({super.key, required this.network, required this.open, required this.onTap, this.below});

  /// Null for the last row: one that hides its name.
  final SeenNetwork? network;
  final bool open;
  final VoidCallback? onTap;
  final Widget? below;

  @override
  Widget build(BuildContext context) {
    final SeenNetwork? n = network;
    final Widget? more = below;
    final String needs = switch (n?.lock) {
      null => '',
      NetworkLock.open => ', open',
      NetworkLock.password => ', needs a password',
      NetworkLock.user => ', needs a user name',
    };
    return Container(
      decoration: BoxDecoration(
        color: open ? RdColors.surface : null,
        border: const Border(bottom: BorderSide(color: RdColors.line)),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: <Widget>[
          Semantics(
            button: true,
            selected: open,
            label: n == null ? 'Another network' : '${n.name}, signal ${n.bars} of 4$needs',
            excludeSemantics: true,
            onTap: onTap,
            child: InkWell(
              onTap: onTap,
              child: Padding(
                padding: const EdgeInsets.symmetric(horizontal: RdSpace.s5, vertical: RdSpace.s4),
                child: Row(
                  children: <Widget>[
                    Expanded(
                      child: Text(
                        n?.name ?? 'Another network',
                        style: RdText.row.copyWith(color: n == null ? RdColors.muted : null),
                        maxLines: 1,
                        overflow: TextOverflow.ellipsis,
                      ),
                    ),
                    const SizedBox(width: RdSpace.s3),
                    if (n == null)
                      Icon(open ? Icons.remove : Icons.add, size: 18, color: RdColors.muted)
                    else ...<Widget>[
                      if (n.lock == NetworkLock.open)
                        const RdLabel('Open')
                      else
                        const Icon(Icons.lock_outline, size: 16, color: RdColors.muted),
                      const SizedBox(width: RdSpace.s3),
                      SignalBars(n.bars),
                    ],
                  ],
                ),
              ),
            ),
          ),
          if (open && more != null) more,
        ],
      ),
    );
  }
}

/// How well a network is received: 1 to 4 bars.
class SignalBars extends StatelessWidget {
  const SignalBars(this.bars, {super.key});

  final int bars;

  @override
  Widget build(BuildContext context) => Row(
        mainAxisSize: MainAxisSize.min,
        crossAxisAlignment: CrossAxisAlignment.end,
        children: <Widget>[
          for (int i = 1; i <= 4; i++) ...<Widget>[
            if (i > 1) const SizedBox(width: 2),
            Container(width: 3, height: 4.0 * i, color: i <= bars ? RdColors.text : RdColors.line),
          ],
        ],
      );
}
