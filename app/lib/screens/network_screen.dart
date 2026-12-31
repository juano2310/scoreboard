import 'package:flutter/material.dart';

import '../board_controller.dart';
import '../services/board_ble.dart';
import '../services/board_exception.dart';
import '../services/place_search.dart';
import '../theme/rd_theme.dart';
import '../widgets/rd_widgets.dart';

/// The Wi-Fi network and the place, for the screen savers that show the time and the weather.
class NetworkScreen extends StatefulWidget {
  const NetworkScreen({super.key, required this.controller});

  final BoardController controller;

  @override
  State<NetworkScreen> createState() => _NetworkScreenState();
}

class _NetworkScreenState extends State<NetworkScreen> {
  late final TextEditingController _name = TextEditingController(text: widget.controller.network?.name ?? '');
  final TextEditingController _password = TextEditingController();
  final TextEditingController _town = TextEditingController();
  bool _readable = false;
  bool _searching = false;
  List<Place>? _places;
  String? _problem;

  @override
  void dispose() {
    _name.dispose();
    _password.dispose();
    _town.dispose();
    super.dispose();
  }

  Future<void> _join() async {
    if (_name.text.isEmpty) {
      return;
    }
    FocusScope.of(context).unfocus();
    await widget.controller.play((BoardBle b) => b.setNetwork(_name.text, _password.text));
  }

  Future<void> _forget() async {
    final bool yes = await askFirst(
      context,
      title: 'Forget the network?',
      text: 'The clock and the weather stop. Everything else goes on as it is.',
      yes: 'Forget',
    );
    if (yes) {
      await widget.controller.play((BoardBle b) => b.setNetwork('', ''));
      _name.clear();
      _password.clear();
    }
  }

  Future<void> _search() async {
    if (_town.text.trim().isEmpty || _searching) {
      return;
    }
    FocusScope.of(context).unfocus();
    setState(() {
      _searching = true;
      _problem = null;
      _places = null;
    });
    List<Place>? found;
    String? problem;
    try {
      found = await widget.controller.places.find(_town.text);
    } on BoardException catch (e) {
      problem = e.message;
    }
    if (mounted) {
      setState(() {
        _searching = false;
        _places = found;
        _problem = problem;
      });
    }
  }

  Future<void> _choose(Place place) async {
    setState(() => _places = null);
    _town.clear();
    await widget.controller.play((BoardBle b) => b.setPlace(place.name, place.latitude, place.longitude));
  }

  static String _words(BoardNetwork network) => switch (network.state) {
        NetworkState.off => 'Give the scoreboard your Wi-Fi network. It has to be a 2.4 GHz one.',
        NetworkState.busy => 'The scoreboard is trying the network. This takes up to half a minute.',
        NetworkState.works => 'The scoreboard has the time and the weather.',
        NetworkState.notFound => 'The scoreboard does not see this network. Check the name, capitals too. '
            'It has to be a 2.4 GHz network.',
        NetworkState.refused => 'The network did not let the scoreboard in. Check the password.',
        NetworkState.noAnswer => 'The Wi-Fi works, but the weather service did not answer. The scoreboard tries again '
            'by itself.',
        NetworkState.noPlace => 'Now choose the place below.',
      };

  @override
  Widget build(BuildContext context) {
    return ListenableBuilder(
      listenable: widget.controller,
      builder: (BuildContext context, Widget? _) {
        final BoardNetwork? network = widget.controller.network;
        final String? error = widget.controller.error;
        if (network == null) {
          return const Scaffold(backgroundColor: RdColors.bg);
        }
        final bool free = !widget.controller.updating;
        final List<Place>? places = _places;
        final String? problem = _problem;
        final bool wrong = network.state == NetworkState.notFound || network.state == NetworkState.refused;
        return RdPage(
          top: RdTopBar(left: RdAction(label: 'Back', onTap: () => Navigator.of(context).pop())),
          children: <Widget>[
            const RdHeadline('Time and weather.'),
            const RdBody('Every half hour the scoreboard joins your Wi-Fi for a few seconds and asks Open-Meteo for the '
                'time and the weather. Only the place is sent there. Nothing else needs Wi-Fi.'),
            if (error != null) RdAlert(error, onTap: widget.controller.clearError),
            RdSection('Wi-Fi', trailing: network.state.label),
            const SizedBox(height: RdSpace.s4),
            RdBody(_words(network), color: wrong ? RdColors.alert : RdColors.muted),
            RdField(name: 'Network', controller: _name),
            RdField(
              name: 'Password',
              controller: _password,
              secret: !_readable,
              action: RdAction(
                label: _readable ? 'Hide' : 'Show',
                onTap: () => setState(() => _readable = !_readable),
              ),
              onSubmitted: (_) => _join(),
            ),
            RdActions(children: <Widget>[
              RdButton(label: 'Connect', filled: true, onPressed: free ? _join : null),
              if (network.name.isNotEmpty) RdButton(label: 'Forget', onPressed: free ? _forget : null),
            ]),
            RdSection('Place', trailing: network.place.isEmpty ? 'None yet' : network.place),
            RdField(name: 'Town', controller: _town, onSubmitted: (_) => _search()),
            RdActions(children: <Widget>[
              RdButton(label: _searching ? 'Searching' : 'Search', onPressed: free && !_searching ? _search : null),
            ]),
            if (problem != null) RdBody(problem, color: RdColors.alert),
            if (places != null && places.isEmpty) const RdBody('No town of that name was found.'),
            if (places != null && places.isNotEmpty) const Hairline(),
            if (places != null)
              for (int i = 0; i < places.length; i++)
                RdIndexRow(
                  index: i + 1,
                  title: places[i].name,
                  detail: places[i].detail,
                  onTap: free ? () => _choose(places[i]) : null,
                ),
          ],
        );
      },
    );
  }
}
