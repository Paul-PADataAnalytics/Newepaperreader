import 'package:flutter/material.dart';
import 'package:flutter_blue_plus/flutter_blue_plus.dart';
import 'package:permission_handler/permission_handler.dart';

import '../main.dart';
import '../models/book_record.dart';
import '../services/ble_service.dart';
import '../services/book_storage_service.dart';
import '../services/sync_service.dart';
import '../services/wifi_transfer_service.dart';
import 'sync_settings_screen.dart';

/// Connection to the EPD-Reader: connect, device status and sync actions.
class BleSyncScreen extends StatefulWidget {
  const BleSyncScreen({super.key});

  @override
  State<BleSyncScreen> createState() => _BleSyncScreenState();
}

class _BleSyncScreenState extends State<BleSyncScreen> {
  final BleService _ble = BleService();
  final BookStorageService _storage = BookStorageService();
  final SyncService _sync = SyncService();
  final WifiTransferSettings _wifi = WifiTransferSettings();
  final TextEditingController _wifiSsid = TextEditingController();
  final TextEditingController _wifiPassword = TextEditingController();
  bool _wifiEnabled = false;
  bool _wifiPasswordVisible = false;
  List<BluetoothDevice> _devices = [];
  bool _busy = false;
  String _busyLabel = '';

  @override
  void initState() {
    super.initState();
    _ble.connected.addListener(_rebuild);
    _ble.deviceInfo.addListener(_rebuild);
    _sync.running.addListener(_rebuild);
    _sync.status.addListener(_rebuild);
    _sync.lastSyncTime.addListener(_rebuild);
    if (!_ble.isConnected) _autoConnect();
    _loadWifiSettings();
  }

  @override
  void dispose() {
    _ble.connected.removeListener(_rebuild);
    _ble.deviceInfo.removeListener(_rebuild);
    _sync.running.removeListener(_rebuild);
    _sync.status.removeListener(_rebuild);
    _sync.lastSyncTime.removeListener(_rebuild);
    _wifiSsid.dispose();
    _wifiPassword.dispose();
    super.dispose();
  }

  void _rebuild() {
    if (mounted) setState(() {});
  }

  Future<void> _loadWifiSettings() async {
    final enabled = await _wifi.getEnabled();
    final ssid = await _wifi.getSsid();
    final password = await _wifi.getPassword();
    if (!mounted) return;
    setState(() {
      _wifiEnabled = enabled;
      _wifiSsid.text = ssid;
      _wifiPassword.text = password;
    });
  }

  Future<void> _saveWifiSettings() async {
    if (_wifiEnabled && _wifiSsid.text.trim().isEmpty) {
      _showSnack('Enter the Wi-Fi network name first.');
      return;
    }
    await _wifi.save(
      enabled: _wifiEnabled,
      ssid: _wifiSsid.text,
      password: _wifiPassword.text,
    );
    _showSnack(
      _wifiEnabled
          ? 'Fast Wi-Fi book uploads enabled'
          : 'Wi-Fi uploads disabled; books will use Bluetooth',
    );
  }

  void _showSnack(String message) {
    if (!mounted) return;
    ScaffoldMessenger.of(
      context,
    ).showSnackBar(SnackBar(content: Text(message)));
  }

  Future<bool> _ensureReady() async {
    final scan = await Permission.bluetoothScan.status;
    final connect = await Permission.bluetoothConnect.status;
    if (!scan.isGranted || !connect.isGranted) {
      _showSnack(
        'Bluetooth permissions are required. Please grant them in app settings.',
      );
      return false;
    }
    if (!await isBluetoothReady()) {
      _showSnack('Bluetooth is off. Please turn it on and try again.');
      return false;
    }
    return true;
  }

  Future<void> _run(String label, Future<void> Function() action) async {
    setState(() {
      _busy = true;
      _busyLabel = label;
    });
    try {
      await action();
    } catch (e) {
      _showSnack('$e');
    } finally {
      if (mounted) setState(() => _busy = false);
    }
  }

  Future<void> _autoConnect() async {
    if (!await _ensureReady()) return;
    await _run('Looking for your EPD-Reader...', () async {
      if (await _ble.autoConnect()) {
        _startBackgroundSync();
      } else {
        final devices = await _ble.scan();
        if (mounted) setState(() => _devices = devices);
      }
    });
  }

  Future<void> _scan() async {
    if (!await _ensureReady()) return;
    await _run('Scanning...', () async {
      final devices = await _ble.scan();
      if (mounted) setState(() => _devices = devices);
      if (devices.isEmpty) {
        _showSnack(
          'No EPD-Reader found. Wake it up and make sure Bluetooth is on in its Settings.',
        );
      }
    });
  }

  Future<void> _connect(BluetoothDevice device) async {
    await _run('Connecting...', () async {
      await _ble.connect(device);
      _startBackgroundSync();
      _showSnack('Connected');
    });
  }

  void _startBackgroundSync() {
    _ble.startBackgroundSync(onBookmarksChanged: _mergeFromDevice);
  }

  Future<int> _mergeFromDevice(List<BookRecord> deviceBooks) async {
    final local = await _storage.loadBooks();
    int changed = 0;
    for (final d in deviceBooks) {
      final i = local.indexWhere((b) => b.isbn == d.isbn);
      if (i < 0 || d.lastUpdated.isAfter(local[i].lastUpdated)) {
        await _storage.addOrUpdateBook(d);
        changed++;
      }
    }
    return changed;
  }

  Future<void> _syncBookmarks() async {
    await _run('Syncing bookmarks...', () async {
      final pulled = await _mergeFromDevice(await _ble.fetchDeviceBookmarks());
      final books = await _storage.loadBooks();
      for (final b in books) {
        await _ble.sendBookProgress(b);
      }
      _showSnack(
        'Bookmarks synced (${books.length} sent, $pulled updated from device)',
      );
    });
  }

  Widget _todoSyncCard(bool connected) {
    final running = _sync.running.value;
    final last = _sync.lastSyncTime.value;
    final status = _sync.status.value;
    final when = last == null
        ? 'Never synced'
        : 'Last sync ${last.day}/${last.month} ${last.hour.toString().padLeft(2, '0')}:${last.minute.toString().padLeft(2, '0')}';
    return Card(
      child: Padding(
        padding: const EdgeInsets.all(16),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            const Row(
              children: [
                Icon(Icons.event_note, color: Color(0xFF00B4D8)),
                SizedBox(width: 12),
                Text(
                  'Todo & calendar sync',
                  style: TextStyle(fontSize: 16, fontWeight: FontWeight.bold),
                ),
              ],
            ),
            const SizedBox(height: 8),
            Text(
              running ? status : (status.isEmpty ? when : '$when\n$status'),
              style: const TextStyle(color: Colors.white60),
            ),
            if (running)
              const Padding(
                padding: EdgeInsets.only(top: 8),
                child: LinearProgressIndicator(),
              ),
            const SizedBox(height: 8),
            Row(
              children: [
                Expanded(
                  child: OutlinedButton.icon(
                    onPressed: () => Navigator.of(context).push(
                      MaterialPageRoute(
                        builder: (_) => const SyncSettingsScreen(),
                      ),
                    ),
                    icon: const Icon(Icons.tune),
                    label: const Text('Settings'),
                  ),
                ),
                const SizedBox(width: 12),
                Expanded(
                  child: FilledButton.icon(
                    onPressed: (connected && !running)
                        ? () => _sync.syncDevice()
                        : null,
                    icon: const Icon(Icons.sync),
                    label: const Text('Sync now'),
                  ),
                ),
              ],
            ),
          ],
        ),
      ),
    );
  }

  Widget _wifiUploadCard() {
    final supported = _ble.deviceInfo.value?.supports('wifi-upload') == true;
    return Card(
      child: Padding(
        padding: const EdgeInsets.all(16),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            const Row(
              children: [
                Icon(Icons.wifi, color: Color(0xFF00B4D8)),
                SizedBox(width: 12),
                Expanded(
                  child: Text(
                    'Fast Wi-Fi book transfers',
                    style: TextStyle(fontSize: 16, fontWeight: FontWeight.bold),
                  ),
                ),
              ],
            ),
            const SizedBox(height: 8),
            const Text(
              'The reader joins your home Wi-Fi only while sending a book, then turns Wi-Fi off. Keep this phone on the same network.',
              style: TextStyle(color: Colors.white60),
            ),
            if (_ble.isConnected && !supported)
              const Padding(
                padding: EdgeInsets.only(top: 8),
                child: Text(
                  'Update the reader firmware to use Wi-Fi uploads.',
                  style: TextStyle(color: Colors.orangeAccent),
                ),
              ),
            SwitchListTile(
              contentPadding: EdgeInsets.zero,
              title: const Text('Use Wi-Fi when available'),
              subtitle: const Text('Falls back to Bluetooth if it fails'),
              value: _wifiEnabled,
              onChanged: (value) => setState(() => _wifiEnabled = value),
            ),
            TextField(
              controller: _wifiSsid,
              enabled: _wifiEnabled,
              autocorrect: false,
              decoration: const InputDecoration(
                labelText: 'Home Wi-Fi network name',
                prefixIcon: Icon(Icons.wifi),
              ),
            ),
            const SizedBox(height: 8),
            TextField(
              controller: _wifiPassword,
              enabled: _wifiEnabled,
              obscureText: !_wifiPasswordVisible,
              decoration: InputDecoration(
                labelText: 'Wi-Fi password',
                prefixIcon: const Icon(Icons.lock_outline),
                suffixIcon: IconButton(
                  icon: Icon(
                    _wifiPasswordVisible
                        ? Icons.visibility_off
                        : Icons.visibility,
                  ),
                  onPressed: () => setState(
                    () => _wifiPasswordVisible = !_wifiPasswordVisible,
                  ),
                ),
              ),
            ),
            const SizedBox(height: 12),
            FilledButton.icon(
              onPressed: _saveWifiSettings,
              icon: const Icon(Icons.save),
              label: const Text('Save transfer settings'),
            ),
          ],
        ),
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    final connected = _ble.isConnected;
    final info = _ble.deviceInfo.value;
    return Scaffold(
      appBar: AppBar(title: const Text('Device')),
      body: ListView(
        padding: const EdgeInsets.all(16),
        children: [
          Card(
            child: Padding(
              padding: const EdgeInsets.all(20),
              child: Row(
                children: [
                  Icon(
                    connected
                        ? Icons.bluetooth_connected
                        : Icons.bluetooth_disabled,
                    size: 48,
                    color: connected ? const Color(0xFF00B4D8) : Colors.white38,
                  ),
                  const SizedBox(width: 16),
                  Expanded(
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: [
                        Text(
                          connected ? 'EPD-Reader connected' : 'Not connected',
                          style: const TextStyle(
                            fontSize: 18,
                            fontWeight: FontWeight.bold,
                          ),
                        ),
                        const SizedBox(height: 4),
                        Text(
                          connected
                              ? (info == null
                                    ? 'Reading device info...'
                                    : 'Firmware ${info.firmware}  ·  Battery ${info.battery}%${info.usb ? ' (USB)' : ''}')
                              : 'Wake the reader with its BOOT button to connect.',
                          style: const TextStyle(color: Colors.white60),
                        ),
                      ],
                    ),
                  ),
                ],
              ),
            ),
          ),
          if (_busy) ...[
            const SizedBox(height: 12),
            const LinearProgressIndicator(),
            const SizedBox(height: 8),
            Text(
              _busyLabel,
              textAlign: TextAlign.center,
              style: const TextStyle(color: Colors.white60),
            ),
          ],
          const SizedBox(height: 16),
          _wifiUploadCard(),
          const SizedBox(height: 16),
          if (connected) ...[
            FilledButton.icon(
              onPressed: _busy ? null : _syncBookmarks,
              icon: const Icon(Icons.sync),
              label: const Text('Sync bookmarks'),
              style: FilledButton.styleFrom(
                minimumSize: const Size.fromHeight(52),
              ),
            ),
            const SizedBox(height: 12),
            OutlinedButton.icon(
              onPressed: _busy
                  ? null
                  : () => _run('Setting the clock...', () async {
                      await _ble.sendTimeSync();
                      _showSnack('Device date and time updated');
                    }),
              icon: const Icon(Icons.schedule),
              label: const Text('Set device clock'),
              style: OutlinedButton.styleFrom(
                minimumSize: const Size.fromHeight(52),
              ),
            ),
            const SizedBox(height: 12),
            _todoSyncCard(connected),
            const SizedBox(height: 24),
            TextButton(
              onPressed: _busy ? null : () => _ble.disconnect(),
              child: const Text(
                'Disconnect',
                style: TextStyle(color: Colors.redAccent),
              ),
            ),
          ] else ...[
            FilledButton.icon(
              onPressed: _busy ? null : _autoConnect,
              icon: const Icon(Icons.bluetooth_searching),
              label: const Text('Connect'),
              style: FilledButton.styleFrom(
                minimumSize: const Size.fromHeight(52),
              ),
            ),
            const SizedBox(height: 12),
            OutlinedButton(
              onPressed: _busy ? null : _scan,
              style: OutlinedButton.styleFrom(
                minimumSize: const Size.fromHeight(52),
              ),
              child: const Text('Scan for devices'),
            ),
            const SizedBox(height: 12),
            for (final d in _devices)
              Card(
                child: ListTile(
                  leading: const Icon(Icons.chrome_reader_mode),
                  title: Text(d.advName.isNotEmpty ? d.advName : 'EPD-Reader'),
                  subtitle: Text(d.remoteId.str),
                  trailing: FilledButton(
                    onPressed: _busy ? null : () => _connect(d),
                    child: const Text('Connect'),
                  ),
                ),
              ),
            const SizedBox(height: 12),
            _todoSyncCard(connected),
          ],
        ],
      ),
    );
  }
}
