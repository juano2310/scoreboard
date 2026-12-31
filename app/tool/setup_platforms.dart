// Finishes the Android, iOS and web projects that `flutter create .` makes: Bluetooth, the app's name
// and its icon.
//
//   flutter create --platforms=android,ios,web --org com.rissodesign --project-name scoreboard .
//   dart run tool/setup_platforms.dart
//
// Safe to run more than once: entries that are already there are left alone.
import 'dart:io';

const String _androidPermissions = '''
    <!-- The firmware comes from the project's web site -->
    <uses-permission android:name="android.permission.INTERNET" />
''';

const String _androidBluetooth = '''
    <!-- Remote control and firmware updates over Bluetooth -->
    <uses-permission android:name="android.permission.BLUETOOTH_SCAN" android:usesPermissionFlags="neverForLocation" />
    <uses-permission android:name="android.permission.BLUETOOTH_CONNECT" />
    <uses-permission android:name="android.permission.BLUETOOTH" android:maxSdkVersion="30" />
    <uses-permission android:name="android.permission.BLUETOOTH_ADMIN" android:maxSdkVersion="30" />
    <uses-permission android:name="android.permission.ACCESS_FINE_LOCATION" android:maxSdkVersion="30" />
    <uses-feature android:name="android.hardware.bluetooth_le" android:required="true" />
''';

const String _iosBluetooth = '''
\t<key>NSBluetoothAlwaysUsageDescription</key>
\t<string>Scoreboard keeps score on the display and updates it over Bluetooth.</string>
\t<key>NSBluetoothPeripheralUsageDescription</key>
\t<string>Scoreboard keeps score on the display and updates it over Bluetooth.</string>
''';

void patchFile(String path, {required String marker, required String anchor, required String insert, bool after = false}) {
  final File file = File(path);
  if (!file.existsSync()) {
    stdout.writeln('skip     $path (not found; run "flutter create ." first)');
    return;
  }
  final String text = file.readAsStringSync();
  if (text.contains(marker)) {
    stdout.writeln('ok       $path (already set)');
    return;
  }
  final int at = text.indexOf(anchor);
  if (at < 0) {
    stdout.writeln('skip     $path (could not find "$anchor")');
    return;
  }
  final int where = after ? at + anchor.length : at;
  file.writeAsStringSync(text.substring(0, where) + insert + text.substring(where));
  stdout.writeln('patched  $path');
}

/// Copies the files in [from] over the ones in [to]: the launcher icons (made by tool/make_icons.py)
/// and the web page the app loads in.
void copyIcons(String from, String to) {
  final Directory source = Directory(from);
  if (!source.existsSync() || !Directory(to).existsSync()) {
    return;
  }
  int count = 0;
  for (final FileSystemEntity entity in source.listSync(recursive: true)) {
    if (entity is File) {
      final String name = entity.path.substring(source.path.length + 1).replaceAll('\\', '/');
      final File target = File('$to/$name');
      target.parent.createSync(recursive: true);
      entity.copySync(target.path);
      count++;
    }
  }
  stdout.writeln('icons    $to ($count files)');
}

void replaceInFile(String path, Pattern from, String to) {
  final File file = File(path);
  if (!file.existsSync()) {
    return;
  }
  final String text = file.readAsStringSync();
  final String changed = text.replaceFirst(from, to);
  if (changed != text) {
    file.writeAsStringSync(changed);
    stdout.writeln('updated  $path');
  }
}

void main() {
  const String manifest = 'android/app/src/main/AndroidManifest.xml';
  patchFile(manifest, marker: 'android.permission.INTERNET', anchor: '    <application', insert: _androidPermissions);
  patchFile(manifest, marker: 'BLUETOOTH_CONNECT', anchor: '    <application', insert: _androidBluetooth);
  replaceInFile(manifest, RegExp(r'android:label="[^"]*"'), 'android:label="Scoreboard"');

  const String plist = 'ios/Runner/Info.plist';
  patchFile(plist, marker: 'NSBluetoothAlwaysUsageDescription', anchor: '<key>CFBundleDevelopmentRegion</key>', insert: _iosBluetooth.trimLeft());
  replaceInFile(
    plist,
    RegExp(r'<key>CFBundleDisplayName</key>\s*<string>[^<]*</string>'),
    '<key>CFBundleDisplayName</key>\n\t<string>Scoreboard</string>',
  );

  copyIcons('tool/icons/android', 'android/app/src/main/res');
  copyIcons('tool/icons/ios', 'ios/Runner/Assets.xcassets/AppIcon.appiconset');
  copyIcons('tool/icons/web', 'web');
  copyIcons('tool/web', 'web'); // index.html with the loading screen, and manifest.json
}
