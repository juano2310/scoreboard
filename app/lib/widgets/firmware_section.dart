import 'package:flutter/material.dart';

import '../board_controller.dart';
import '../services/board_ble.dart';
import '../services/board_exception.dart';
import '../services/firmware_feed.dart';
import '../theme/rd_theme.dart';
import 'rd_widgets.dart';

/// Shows the installed and the newest firmware, and installs the newest over Bluetooth.
class FirmwareSection extends StatefulWidget {
  const FirmwareSection({super.key, required this.controller, required this.status});

  final BoardController controller;
  final BoardStatus status;

  @override
  State<FirmwareSection> createState() => _FirmwareSectionState();
}

class _FirmwareSectionState extends State<FirmwareSection> with AutomaticKeepAliveClientMixin<FirmwareSection> {
  FirmwareRelease? _latest;
  String? _error;

  // The section stays when it scrolls out of view in the middle of an update.
  @override
  bool get wantKeepAlive => true;

  @override
  void initState() {
    super.initState();
    _check();
  }

  Future<void> _check() async {
    if (_error != null) {
      setState(() => _error = null);
    }
    try {
      final FirmwareRelease release = await widget.controller.feed.latest();
      if (mounted) {
        setState(() => _latest = release);
      }
    } on BoardException catch (e) {
      if (mounted) {
        setState(() => _error = e.message);
      }
    }
  }

  @override
  Widget build(BuildContext context) {
    super.build(context);
    final FirmwareRelease? latest = _latest;
    final String? step = widget.controller.updateStep;
    final String? error = _error;
    final String installed = widget.status.version;
    final bool newer = latest != null &&
        latest.board == widget.status.board &&
        FirmwareFeed.isNewer(latest.version, installed);

    final String text;
    if (step != null) {
      text = step;
    } else if (error != null) {
      text = error;
    } else if (latest == null) {
      text = 'Looking for a new version.';
    } else if (newer) {
      text = 'Version ${latest.version} is ready to install. Keep the phone close. The score is kept.';
    } else if (latest.board != widget.status.board) {
      text = 'The latest release, ${latest.version}, has no update for this scoreboard.';
    } else {
      text = 'This is the latest version.';
    }

    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: <Widget>[
        RdSection('Firmware', trailing: installed),
        const SizedBox(height: RdSpace.s4),
        RdBody(text, color: error != null && step == null ? RdColors.alert : RdColors.muted),
        if (step != null)
          Padding(
            padding: const EdgeInsets.fromLTRB(RdSpace.s5, 0, RdSpace.s5, RdSpace.s5),
            child: LinearProgressIndicator(value: widget.controller.updateDone, minHeight: 2),
          ),
        if (step == null)
          RdActions(children: <Widget>[
            if (latest != null && newer)
              RdButton(label: 'Update', filled: true, onPressed: () => widget.controller.install(latest))
            else
              RdButton(label: 'Check again', onPressed: _check),
          ]),
      ],
    );
  }
}
