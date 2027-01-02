import 'package:flutter/material.dart';

import '../board_controller.dart';
import '../services/board_ble.dart';
import '../services/board_exception.dart';
import '../services/place_search.dart';
import '../theme/rd_theme.dart';
import '../widgets/network_row.dart';
import '../widgets/rd_widgets.dart';

/// The Wi-Fi network and the place, for the screen savers that show the time and the weather.
class NetworkScreen extends StatefulWidget {
  const NetworkScreen({super.key, required this.controller});

  final BoardController controller;

  @override
  State<NetworkScreen> createState() => _NetworkScreenState();
}

class _NetworkScreenState extends State<NetworkScreen> {
  late final TextEditingController _name = TextEditingController(text: _canLook ? '' : widget.controller.network?.name);
  final TextEditingController _password = TextEditingController();
  final TextEditingController _town = TextEditingController();
  bool _readable = false;

  /// What the scoreboard sees. Null until it has looked.
  List<SeenNetwork>? _seen;
  bool _looking = false;

  /// The list is open. Otherwise the network it has.
  late bool _choosing = widget.controller.network?.name.isEmpty ?? true;

  /// The name of the network that is being joined, empty for one to type in.
  String? _open;
  String? _wifiProblem;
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

  bool get _canLook => widget.controller.network?.canLook ?? false;

  @override
  void initState() {
    super.initState();
    if (_choosing && _canLook) {
      _look();
    }
  }

  /// Asks the scoreboard which networks there are. A phone may not tell an app that.
  Future<void> _look() async {
    if (_looking) {
      return;
    }
    setState(() {
      _choosing = true;
      _looking = true;
      _wifiProblem = null;
    });
    List<SeenNetwork>? seen;
    String? problem;
    try {
      seen = await widget.controller.look();
    } on BoardException catch (e) {
      problem = e.message;
    }
    if (mounted) {
      setState(() {
        _looking = false;
        _seen = seen ?? _seen;
        _wifiProblem = problem;
      });
    }
  }

  void _unfold(String name) => setState(() {
        _open = _open == name ? null : name;
        _wifiProblem = null;
        _name.clear();
        _password.clear();
      });

  Future<void> _join(String name, {bool secret = true}) async {
    if (name.isEmpty) {
      return;
    }
    if (secret && _password.text.isNotEmpty && _password.text.length < 8) {
      setState(() => _wifiProblem = 'A Wi-Fi password has at least 8 characters.');
      return;
    }
    FocusScope.of(context).unfocus();
    await widget.controller.play((BoardBle b) => b.setNetwork(name, secret ? _password.text : ''));
    if (mounted && widget.controller.error == null) {
      setState(() {
        _choosing = false;
        _open = null;
        _wifiProblem = null;
      });
    }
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
      if (mounted && _canLook) {
        await _look();
      }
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

  Widget _passwordField(VoidCallback onDone, {bool autofocus = false}) => RdField(
        name: 'Password',
        controller: _password,
        secret: !_readable,
        autofocus: autofocus,
        action: RdAction(
          label: _readable ? 'Hide' : 'Show',
          onTap: () => setState(() => _readable = !_readable),
        ),
        onSubmitted: (_) => onDone(),
      );

  Widget _connect(VoidCallback? onPressed) =>
      RdActions(children: <Widget>[RdButton(label: 'Connect', filled: true, onPressed: onPressed)]);

  /// What stands below the network that was tapped.
  Widget _below(SeenNetwork network, bool free) {
    if (network.lock == NetworkLock.user) {
      return const RdBody('This one asks for a user name too. The scoreboard cannot join such a network.');
    }
    final bool secret = network.lock == NetworkLock.password;
    void join() => _join(network.name, secret: secret);
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: <Widget>[
        if (secret) _passwordField(join, autofocus: true),
        _connect(free ? join : null),
      ],
    );
  }

  /// The networks to choose from.
  List<Widget> _list(BoardNetwork network, bool free) {
    final List<SeenNetwork>? seen = _seen;
    final String? problem = _wifiProblem;
    final String text;
    if (_looking) {
      text = 'The scoreboard is looking for networks. This takes a few seconds.';
    } else if (seen != null && seen.isEmpty) {
      text = 'The scoreboard sees no network here. It can only use 2.4 GHz ones.';
    } else {
      text = 'Choose yours. These are the networks the scoreboard sees and can use, all 2.4 GHz.';
    }
    return <Widget>[
      const SizedBox(height: RdSpace.s4),
      if (problem != null) RdBody(problem, color: RdColors.alert) else RdBody(text),
      if (_looking) const LinearProgressIndicator(minHeight: 1) else const Hairline(),
      for (final SeenNetwork n in seen ?? const <SeenNetwork>[])
        NetworkRow(
          network: n,
          open: n.name == _open,
          onTap: () => _unfold(n.name),
          below: _below(n, free),
        ),
      if (seen != null || !_looking)
        NetworkRow(
          network: null,
          open: _open == '',
          onTap: () => _unfold(''),
          below: Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: <Widget>[
              const RdBody('For one that hides its name. Capitals count.'),
              RdField(name: 'Network', controller: _name),
              _passwordField(() => _join(_name.text)),
              _connect(free ? () => _join(_name.text) : null),
            ],
          ),
        ),
      RdActions(children: <Widget>[
        RdButton(label: 'Look again', onPressed: free && !_looking ? _look : null),
        if (network.name.isNotEmpty)
          RdButton(
            label: 'Cancel',
            onPressed: () => setState(() {
              _choosing = false;
              _open = null;
              _wifiProblem = null;
            }),
          ),
      ]),
    ];
  }

  /// The network it has.
  List<Widget> _current(BoardNetwork network, bool free) {
    final bool refused = network.state == NetworkState.refused;
    final bool wrong = refused || network.state == NetworkState.notFound;
    final String? problem = _wifiProblem;
    return <Widget>[
      Padding(
        padding: const EdgeInsets.fromLTRB(RdSpace.s5, RdSpace.s4, RdSpace.s5, RdSpace.s2),
        child: Text(network.name, style: RdText.title),
      ),
      RdBody(problem ?? _words(network), color: wrong || problem != null ? RdColors.alert : RdColors.muted),
      if (network.state == NetworkState.busy) const LinearProgressIndicator(minHeight: 1) else const Hairline(),
      if (refused) _passwordField(() => _join(network.name)),
      if (refused) _connect(free ? () => _join(network.name) : null),
      RdActions(children: <Widget>[
        RdButton(label: 'Other network', onPressed: free ? _look : null),
        RdButton(label: 'Forget', onPressed: free ? _forget : null),
      ]),
    ];
  }

  /// For a firmware that cannot tell which networks there are.
  List<Widget> _typed(BoardNetwork network, bool free) {
    final bool wrong = network.state == NetworkState.notFound || network.state == NetworkState.refused;
    final String? problem = _wifiProblem;
    return <Widget>[
      const SizedBox(height: RdSpace.s4),
      RdBody(problem ?? _words(network), color: wrong || problem != null ? RdColors.alert : RdColors.muted),
      RdField(name: 'Network', controller: _name),
      _passwordField(() => _join(_name.text)),
      RdActions(children: <Widget>[
        RdButton(label: 'Connect', filled: true, onPressed: free ? () => _join(_name.text) : null),
        if (network.name.isNotEmpty) RdButton(label: 'Forget', onPressed: free ? _forget : null),
      ]),
      const RdBody('With the latest firmware you can choose the network from a list.'),
    ];
  }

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
        return RdPage(
          top: RdTopBar(left: RdAction(label: 'Back', onTap: () => Navigator.of(context).pop())),
          children: <Widget>[
            const RdHeadline('Time and weather.'),
            const RdBody('Every half hour the scoreboard joins your Wi-Fi for a few seconds and asks Open-Meteo for the '
                'time and the weather. Only the place is sent there. Nothing else needs Wi-Fi.'),
            if (error != null) RdAlert(error, onTap: widget.controller.clearError),
            RdSection('Wi-Fi', trailing: network.state.label),
            if (!network.canLook)
              ..._typed(network, free)
            else if (_choosing)
              ..._list(network, free)
            else
              ..._current(network, free),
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
