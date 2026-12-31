import 'package:flutter/material.dart';

/// Risso Design: black and bone, hairlines, square corners, small uppercase labels. The numbers are
/// the ones in site/tokens.css. Colour is kept for the display and for status.
abstract final class RdColors {
  static const Color bg = Color(0xFF0A0A09);
  static const Color surface = Color(0xFF141413);
  static const Color line = Color(0xFF2A2A27);
  static const Color faint = Color(0xFF807F78);
  static const Color muted = Color(0xFF8E8D86);
  static const Color text = Color(0xFFF2F1EC);
  static const Color ok = Color(0xFF57A6FF);
  static const Color alert = Color(0xFFFF6A3D);

  /// A lamp of the display that is off.
  static const Color lampOff = Color(0xFF1B1B19);
}

abstract final class RdSpace {
  static const double s1 = 4;
  static const double s2 = 8;
  static const double s3 = 12;
  static const double s4 = 18;
  static const double s5 = 24;
  static const double s6 = 32;
  static const double s7 = 40;

  static const double topBar = 52;
  static const double control = 48;

  /// The widest a column of text and rows gets.
  static const double measure = 720;
}

abstract final class RdText {
  static const String sans = 'Archivo';
  static const String expanded = 'ArchivoExpanded';
  static const String monoFamily = 'JetBrainsMono';

  static const TextStyle display = TextStyle(
    color: RdColors.text,
    fontFamily: expanded,
    fontSize: 40,
    height: 1.02,
    fontWeight: FontWeight.w400,
    letterSpacing: -1.3,
  );

  static const TextStyle title = TextStyle(
    color: RdColors.text,
    fontFamily: expanded,
    fontSize: 26,
    height: 1.12,
    fontWeight: FontWeight.w500,
    letterSpacing: -0.6,
  );

  static const TextStyle row = TextStyle(
    color: RdColors.text,
    fontFamily: sans,
    fontSize: 20,
    height: 1.2,
    fontWeight: FontWeight.w400,
    letterSpacing: -0.3,
  );

  static const TextStyle body = TextStyle(
    color: RdColors.text,
    fontFamily: sans,
    fontSize: 15,
    height: 1.5,
    fontWeight: FontWeight.w400,
  );

  static const TextStyle label = TextStyle(
    color: RdColors.muted,
    fontFamily: monoFamily,
    fontFamilyFallback: <String>['Menlo', 'Roboto Mono', 'Courier'],
    fontSize: 11,
    height: 1.3,
    fontWeight: FontWeight.w500,
    letterSpacing: 1.6,
  );

  /// The product name in the top bar.
  static const TextStyle lockup = TextStyle(
    color: RdColors.text,
    fontFamily: expanded,
    fontSize: 15,
    height: 1.2,
    fontWeight: FontWeight.w700,
    letterSpacing: 3,
  );
}

ThemeData buildRdTheme() {
  final ThemeData base = ThemeData(brightness: Brightness.dark, useMaterial3: true, fontFamily: RdText.sans);
  return base.copyWith(
    scaffoldBackgroundColor: RdColors.bg,
    colorScheme: const ColorScheme.dark(
      primary: RdColors.text,
      onPrimary: RdColors.bg,
      secondary: RdColors.text,
      onSecondary: RdColors.bg,
      surface: RdColors.bg,
      onSurface: RdColors.text,
      error: RdColors.alert,
      onError: RdColors.bg,
    ),
    splashFactory: NoSplash.splashFactory,
    highlightColor: RdColors.surface,
    dividerColor: RdColors.line,
    progressIndicatorTheme: const ProgressIndicatorThemeData(
      color: RdColors.text,
      linearTrackColor: RdColors.line,
    ),
  );
}
