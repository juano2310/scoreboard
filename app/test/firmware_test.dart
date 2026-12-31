import 'dart:convert';
import 'dart:typed_data';

import 'package:crypto/crypto.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:http/http.dart' as http;
import 'package:http/testing.dart';
import 'package:scoreboard/services/board_exception.dart';
import 'package:scoreboard/services/firmware_feed.dart';

final Uint8List image = Uint8List.fromList(List<int>.generate(4000, (int i) => i & 0xFF));

/// The web site, with the files tools/pack_firmware.py makes.
FirmwareFeed site({Uint8List? body, String? board = '64x32', int status = 200}) {
  return FirmwareFeed(
    client: MockClient((http.Request request) async {
      expect(request.url.toString(), startsWith(FirmwareFeed.address));
      if (request.url.path.endsWith('manifest.json')) {
        return http.Response(
          jsonEncode(<String, Object?>{
            'version': '0.2.0',
            if (board != null) 'board': board,
            'files': <String, Object?>{
              'app': <String, Object?>{
                'file': 'scoreboard-app.bin',
                'size': image.length,
                'sha256': sha256.convert(image).toString(),
              },
            },
          }),
          status,
        );
      }
      expect(request.url.path, endsWith('scoreboard-app.bin'));
      return http.Response.bytes(body ?? image, 200);
    }),
  );
}

void main() {
  test('the latest release is found and downloaded', () async {
    final FirmwareFeed feed = site();
    final FirmwareRelease release = await feed.latest();
    expect(release.version, '0.2.0');
    expect(release.board, '64x32');
    expect(await feed.download(release), image);
  });

  test('a release from before the Bluetooth link names no board', () async {
    expect((await site(board: null).latest()).board, isEmpty);
  });

  test('a damaged download is refused', () async {
    final FirmwareFeed feed = site(body: Uint8List.fromList(<int>[...image.sublist(0, 3999), 0]));
    final FirmwareRelease release = await feed.latest();
    await expectLater(feed.download(release), throwsA(isA<BoardException>()));
  });

  test('a site without firmware says so', () async {
    await expectLater(site(status: 404).latest(), throwsA(isA<BoardException>()));
  });

  test('only a newer version is offered, and a development build is always offered the release', () {
    expect(FirmwareFeed.isNewer('0.2.0', '0.1.9'), isTrue);
    expect(FirmwareFeed.isNewer('0.10.0', '0.9.9'), isTrue);
    expect(FirmwareFeed.isNewer('0.2.0', '0.2.0'), isFalse);
    expect(FirmwareFeed.isNewer('0.1.9', '0.2.0'), isFalse);
    expect(FirmwareFeed.isNewer('0.2.0', '0.0.0-dev'), isTrue);
    expect(FirmwareFeed.isNewer('soon', '0.2.0'), isFalse);
  });
}
