import 'dart:async';
import 'dart:io';
import 'dart:math';

import 'package:shared_preferences/shared_preferences.dart';

import 'ble_service.dart';

class WifiTransferSettings {
  static const String _enabledKey = 'wifi_upload_enabled';
  static const String _ssidKey = 'wifi_upload_ssid';
  static const String _passwordKey = 'wifi_upload_password';

  Future<bool> getEnabled() async {
    final prefs = await SharedPreferences.getInstance();
    return prefs.getBool(_enabledKey) ?? false;
  }

  Future<String> getSsid() async {
    final prefs = await SharedPreferences.getInstance();
    return prefs.getString(_ssidKey) ?? '';
  }

  Future<String> getPassword() async {
    final prefs = await SharedPreferences.getInstance();
    return prefs.getString(_passwordKey) ?? '';
  }

  Future<void> save({
    required bool enabled,
    required String ssid,
    required String password,
  }) async {
    final prefs = await SharedPreferences.getInstance();
    await prefs.setBool(_enabledKey, enabled);
    await prefs.setString(_ssidKey, ssid.trim());
    await prefs.setString(_passwordKey, password);
  }
}

class WifiUploadException implements Exception {
  final String message;
  WifiUploadException(this.message);

  @override
  String toString() => message;
}

class WifiTransferService {
  final BleService _ble = BleService();
  final WifiTransferSettings settings = WifiTransferSettings();

  Future<void> uploadFile(
    File file,
    String fileName, {
    void Function(double progress)? onProgress,
    void Function(String status)? onStatus,
    UploadController? controller,
  }) async {
    if (!_ble.isConnected) {
      throw WifiUploadException('Connect to the reader over Bluetooth first.');
    }
    if (_ble.deviceInfo.value?.supports('wifi-upload') != true) {
      throw WifiUploadException(
        'This reader firmware does not support Wi-Fi uploads.',
      );
    }
    if (!await settings.getEnabled()) {
      throw WifiUploadException('Wi-Fi transfers are not enabled.');
    }

    final ssid = await settings.getSsid();
    final password = await settings.getPassword();
    if (ssid.isEmpty) {
      throw WifiUploadException('Set the Wi-Fi network in Device settings.');
    }

    final random = Random.secure();
    final token = List.generate(
      32,
      (_) => '0123456789abcdef'[random.nextInt(16)],
    ).join();
    final response = await _ble.request({
      't': 'WIFI_UPLOAD_START',
      'ssid': ssid,
      'password': password,
      'token': token,
    }, timeout: const Duration(seconds: 30));
    if (response['ok'] != true) {
      throw WifiUploadException(
        (response['error'] ?? 'The reader could not start Wi-Fi') as String,
      );
    }

    final url = response['url'] as String?;
    if (url == null || url.isEmpty) {
      throw WifiUploadException(
        'The reader did not provide an upload address.',
      );
    }
    onStatus?.call('Connected to reader over Wi-Fi');

    final client = HttpClient();
    client.connectionTimeout = const Duration(seconds: 10);
    try {
      final uri = Uri.parse('$url?name=${Uri.encodeQueryComponent(fileName)}');
      final request = await client.postUrl(uri);
      request.headers
        ..set(HttpHeaders.contentTypeHeader, 'application/octet-stream')
        ..set('X-NER-Token', token)
        ..contentLength = await file.length();

      var sent = 0;
      final total = await file.length();
      await for (final chunk in file.openRead()) {
        if (controller?.isCancelled == true) {
          throw UploadCancelled();
        }
        request.add(chunk);
        await request.flush();
        sent += chunk.length;
        onProgress?.call(total == 0 ? 1 : sent / total);
      }
      onStatus?.call('Saving on reader...');
      final uploadResponse = await request.close().timeout(
        const Duration(minutes: 2),
      );
      await uploadResponse.drain<void>();
      if (uploadResponse.statusCode != HttpStatus.ok) {
        throw WifiUploadException(
          'Reader rejected Wi-Fi upload (HTTP ${uploadResponse.statusCode})',
        );
      }
      onProgress?.call(1);
    } on SocketException catch (e) {
      throw WifiUploadException(
        'Wi-Fi transfer failed. Check that the phone is on "$ssid": ${e.message}',
      );
    } on TimeoutException {
      throw WifiUploadException('Wi-Fi transfer timed out.');
    } finally {
      client.close(force: true);
      try {
        await _ble.request({
          't': 'WIFI_UPLOAD_STOP',
        }, timeout: const Duration(seconds: 10));
      } catch (_) {}
    }
  }
}
