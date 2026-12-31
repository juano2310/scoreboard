/// Something went wrong that the person can read about.
class BoardException implements Exception {
  const BoardException(this.message);

  final String message;

  @override
  String toString() => message;
}
