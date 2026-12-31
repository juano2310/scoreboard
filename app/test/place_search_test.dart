import 'dart:convert';

import 'package:flutter_test/flutter_test.dart';
import 'package:http/http.dart' as http;
import 'package:http/testing.dart';
import 'package:scoreboard/services/board_exception.dart';
import 'package:scoreboard/services/place_search.dart';

/// The list of places, with two towns of the same name.
PlaceSearch atlas({int status = 200, String? body}) {
  return PlaceSearch(
    client: MockClient((http.Request request) async {
      expect(request.url.toString(), startsWith(PlaceSearch.address));
      expect(request.url.queryParameters['name'], 'spring');
      return http.Response(
        body ??
            jsonEncode(<String, Object?>{
              'results': <Object?>[
                <String, Object?>{
                  'name': 'Springfield',
                  'latitude': 37.21533,
                  'longitude': -93.29824,
                  'country': 'United States',
                  'admin1': 'Missouri',
                },
                <String, Object?>{'name': 'Springfield', 'latitude': -43, 'longitude': 171.9, 'country': 'New Zealand'},
              ],
            }),
        status,
      );
    }),
  );
}

void main() {
  test('towns are found, and told apart', () async {
    final List<Place> found = await atlas().find(' spring ');
    expect(found.map((Place p) => p.detail), <String>['Missouri, United States', 'New Zealand']);
    expect(found.last.latitude, -43);
  });

  test('no town is an empty list, and trouble is said in words', () async {
    expect(await atlas(body: '{"generationtime_ms":0.5}').find('spring'), isEmpty);
    await expectLater(atlas(status: 500).find('spring'), throwsA(isA<BoardException>()));
    await expectLater(atlas(body: '<html>').find('spring'), throwsA(isA<BoardException>()));
  });
}
