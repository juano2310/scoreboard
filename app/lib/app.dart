import 'package:flutter/material.dart';

import 'board_controller.dart';
import 'screens/connect_screen.dart';
import 'screens/remote_screen.dart';
import 'theme/rd_theme.dart';

class ScoreboardApp extends StatefulWidget {
  const ScoreboardApp({super.key, required this.controller});

  final BoardController controller;

  @override
  State<ScoreboardApp> createState() => _ScoreboardAppState();
}

class _ScoreboardAppState extends State<ScoreboardApp> {
  final GlobalKey<NavigatorState> _navigator = GlobalKey<NavigatorState>();
  bool _linked = false;

  @override
  void initState() {
    super.initState();
    widget.controller.addListener(_changed);
  }

  @override
  void dispose() {
    widget.controller.removeListener(_changed);
    super.dispose();
  }

  /// When the connection ends, the settings and the list of sports close with it.
  void _changed() {
    final bool linked = widget.controller.state == LinkState.linked;
    if (_linked && !linked) {
      _navigator.currentState?.popUntil((Route<dynamic> route) => route.isFirst);
    }
    _linked = linked;
  }

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'Scoreboard',
      debugShowCheckedModeBanner: false,
      navigatorKey: _navigator,
      theme: buildRdTheme(),
      home: ListenableBuilder(
        listenable: widget.controller,
        builder: (BuildContext context, Widget? _) => widget.controller.state == LinkState.linked
            ? RemoteScreen(controller: widget.controller)
            : ConnectScreen(controller: widget.controller),
      ),
    );
  }
}
