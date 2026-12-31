import 'dart:convert';

import 'package:http/http.dart' as http;

import 'board_exception.dart';

/// A town the weather can be for.
class Place {
  const Place({required this.name, required this.detail, required this.latitude, required this.longitude});

  final String name;

  /// Tells two of the same name apart: "Ohio, United States".
  final String detail;
  final double latitude;
  final double longitude;
}

/// Finds a town by its name, at the service the scoreboard gets its weather from (Open-Meteo).
class PlaceSearch {
  PlaceSearch({http.Client? client}) : _client = client ?? http.Client();

  static const String address = 'https://geocoding-api.open-meteo.com/v1/search';

  final http.Client _client;

  Future<List<Place>> find(String name) async {
    final http.Response response;
    try {
      response = await _client
          .get(Uri.parse(address).replace(queryParameters: <String, String>{
            'name': name.trim(),
            'count': '6',
            'language': 'en',
            'format': 'json',
          }))
          .timeout(const Duration(seconds: 12));
    } catch (_) {
      throw const BoardException('The list of places did not answer. Check the internet connection.');
    }
    if (response.statusCode != 200) {
      throw BoardException('The list of places answered ${response.statusCode}.');
    }
    try {
      final Map<String, Object?> json = jsonDecode(utf8.decode(response.bodyBytes)) as Map<String, Object?>;
      return <Place>[
        for (final Object? r in (json['results'] as List<Object?>?) ?? const <Object?>[]) _place(r! as Map<String, Object?>),
      ];
    } catch (_) {
      throw const BoardException('The list of places could not be read.');
    }
  }

  static Place _place(Map<String, Object?> json) => Place(
        name: json['name']! as String,
        detail: <String>[
          for (final String key in const <String>['admin1', 'country'])
            if (json[key] case final String part when part != json['name']) part,
        ].join(', '),
        latitude: (json['latitude']! as num).toDouble(),
        longitude: (json['longitude']! as num).toDouble(),
      );
}
