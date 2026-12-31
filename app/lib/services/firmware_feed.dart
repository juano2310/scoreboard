import 'dart:convert';
import 'dart:typed_data';

import 'package:crypto/crypto.dart';
import 'package:http/http.dart' as http;

import 'board_exception.dart';

/// The newest firmware on the project's web site.
class FirmwareRelease {
  const FirmwareRelease({
    required this.version,
    required this.board,
    required this.file,
    required this.size,
    required this.sha256,
  });

  final String version;

  /// The board it is for. Empty for the first releases, which came before the Bluetooth link and
  /// cannot be installed over it.
  final String board;
  final String file;
  final int size;
  final String sha256;
}

/// Reads the firmware the web site publishes (made by .github/workflows/pages.yml).
class FirmwareFeed {
  FirmwareFeed({http.Client? client}) : _client = client ?? http.Client();

  static const String address = 'https://juano2310.github.io/scoreboard/firmware/';

  final http.Client _client;

  Future<http.Response> _get(String file, Duration limit) async {
    final http.Response response;
    try {
      response = await _client.get(Uri.parse('$address$file')).timeout(limit);
    } catch (_) {
      throw const BoardException('The firmware site did not answer. Check the internet connection.');
    }
    if (response.statusCode == 404) {
      throw const BoardException('No firmware has been published yet.');
    }
    if (response.statusCode != 200) {
      throw BoardException('The firmware site answered ${response.statusCode}.');
    }
    return response;
  }

  Future<FirmwareRelease> latest() async {
    final http.Response response = await _get('manifest.json', const Duration(seconds: 12));
    try {
      final Map<String, Object?> json = jsonDecode(utf8.decode(response.bodyBytes)) as Map<String, Object?>;
      final Map<String, Object?> app = (json['files']! as Map<String, Object?>)['app']! as Map<String, Object?>;
      return FirmwareRelease(
        version: json['version']! as String,
        board: (json['board'] as String?) ?? '',
        file: app['file']! as String,
        size: app['size']! as int,
        sha256: app['sha256']! as String,
      );
    } catch (_) {
      throw const BoardException('The firmware list could not be read.');
    }
  }

  /// The image, checked against the checksum in the list.
  Future<Uint8List> download(FirmwareRelease release) async {
    final Uint8List image = (await _get(release.file, const Duration(seconds: 90))).bodyBytes;
    if (image.length != release.size || sha256.convert(image).toString() != release.sha256) {
      throw const BoardException('The download was damaged. Try again.');
    }
    return image;
  }

  /// Whether [offered] should be offered to a scoreboard that runs [installed]. A build that is
  /// not a release (it has a suffix) is always offered the release.
  static bool isNewer(String offered, String installed) {
    List<int>? parts(String version) {
      final RegExpMatch? m = RegExp(r'^(\d+)\.(\d+)\.(\d+)$').firstMatch(version.trim());
      return m == null ? null : <int>[for (int i = 1; i <= 3; i++) int.parse(m.group(i)!)];
    }

    final List<int>? a = parts(offered);
    final List<int>? b = parts(installed);
    if (a == null) {
      return false;
    }
    if (b == null) {
      return true;
    }
    for (int i = 0; i < 3; i++) {
      if (a[i] != b[i]) {
        return a[i] > b[i];
      }
    }
    return false;
  }
}
