# Scoreboard app

Remote control and firmware updates for the Scoreboard, over Bluetooth. Android, iOS and the browser.
What it does and how to run it is in the [main README](../README.md#the-app).

| Folder | What |
|---|---|
| `lib/services` | Bluetooth, the messages, the picture and the firmware on the web site. No screens |
| `lib/board_controller.dart` | The state all screens show |
| `lib/screens`, `lib/widgets` | The screens, in the Risso Design style |
| `test` | Tests, with a scoreboard played by `fake_board.dart` |
| `test/samples` | Written by the firmware's own tests, so both sides are checked against the same bytes |
| `tool` | Icons, the web page, and what `flutter create` leaves out |
