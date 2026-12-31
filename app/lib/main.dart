import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:wakelock_plus/wakelock_plus.dart';

import 'app.dart';
import 'board_controller.dart';

void main() {
  WidgetsFlutterBinding.ensureInitialized();
  SystemChrome.setSystemUIOverlayStyle(SystemUiOverlayStyle.light);
  final BoardController controller = BoardController(
    keepAwake: ({required bool enable}) => WakelockPlus.toggle(enable: enable),
  );
  runApp(ScoreboardApp(controller: controller));
  controller.start();
}
