import 'dart:convert';
import 'dart:io';

import 'package:path_provider/path_provider.dart';
import 'package:shared_preferences/shared_preferences.dart';

import '../models/catalogue_book.dart';

class CatalogueException implements Exception {
  final String message;
  CatalogueException(this.message);

  @override
  String toString() => message;
}

class CatalogueFilterOptions {
  final List<String> topics;
  final List<String> extensions;

  const CatalogueFilterOptions({
    required this.topics,
    required this.extensions,
  });
}

class CatalogueService {
  static const String defaultBaseUrl = 'https://192.168.68.111';
  static const String _baseUrlKey = 'catalogue_base_url';

  Future<String> getBaseUrl() async {
    final prefs = await SharedPreferences.getInstance();
    return _normalizeBaseUrl(prefs.getString(_baseUrlKey) ?? defaultBaseUrl);
  }

  Future<void> setBaseUrl(String value) async {
    final baseUrl = _normalizeBaseUrl(value);
    Uri.parse(baseUrl);
    final prefs = await SharedPreferences.getInstance();
    await prefs.setString(_baseUrlKey, baseUrl);
  }

  String _normalizeBaseUrl(String value) {
    var result = value.trim();
    if (result.isEmpty) {
      result = defaultBaseUrl;
    }
    if (!result.contains('://')) {
      result = 'https://$result';
    }
    while (result.endsWith('/')) {
      result = result.substring(0, result.length - 1);
    }
    if (result.endsWith('/api')) {
      result = result.substring(0, result.length - 4);
    }
    return result;
  }

  Uri _apiUri(String baseUrl, String path, [Map<String, String>? query]) {
    final base = Uri.parse(baseUrl);
    return base.replace(
      path: '${base.path == '/' ? '' : base.path}/$path'.replaceFirst(
        RegExp(r'^//'),
        '/',
      ),
      queryParameters: query,
    );
  }

  HttpClient _clientFor(Uri uri) {
    final client = HttpClient();
    client.connectionTimeout = const Duration(seconds: 10);
    client.badCertificateCallback = (certificate, host, port) =>
        host == uri.host;
    return client;
  }

  Future<CatalogueFilterOptions> getFilterOptions() async {
    final baseUrl = await getBaseUrl();
    final taxonomyUri = _apiUri(baseUrl, 'api/taxonomy');
    final typesUri = _apiUri(baseUrl, 'api/filetypes');
    final results = await Future.wait([
      _getJsonUri(taxonomyUri),
      _getJsonUri(typesUri, expectList: true),
    ]);
    final topics = <String>{};
    final taxonomy = results[0];
    final subjects = taxonomy['subjects'];
    if (subjects is List) {
      for (final subject in subjects.whereType<Map<String, dynamic>>()) {
        final subjectTopics = subject['topics'];
        if (subjectTopics is! List) continue;
        for (final topic in subjectTopics.whereType<Map<String, dynamic>>()) {
          final name = topic['name']?.toString().trim() ?? '';
          if (name.isNotEmpty) topics.add(name);
        }
      }
    }
    final extensions = <String>{};
    final fileTypes = results[1]['items'];
    if (fileTypes is List) {
      for (final fileType in fileTypes.whereType<Map<String, dynamic>>()) {
        final extension =
            fileType['filetypeextension']?.toString().trim().toLowerCase() ??
            '';
        if (extension.isNotEmpty) extensions.add(extension);
      }
    }
    final topicList = topics.toList()
      ..sort((a, b) => a.toLowerCase().compareTo(b.toLowerCase()));
    final extensionList = extensions.toList()..sort((a, b) => a.compareTo(b));
    return CatalogueFilterOptions(topics: topicList, extensions: extensionList);
  }

  Future<Map<String, dynamic>> _getJsonUri(
    Uri uri, {
    bool expectList = false,
  }) async {
    final client = _clientFor(uri);
    try {
      final request = await client.getUrl(uri);
      request.headers.set(HttpHeaders.acceptHeader, 'application/json');
      final response = await request.close().timeout(
        const Duration(seconds: 30),
      );
      final body = await response.transform(utf8.decoder).join();
      if (response.statusCode != 200) {
        throw CatalogueException(
          'Catalogue returned HTTP ${response.statusCode}',
        );
      }
      final decoded = jsonDecode(body);
      if (expectList && decoded is List) {
        return {'items': decoded};
      }
      if (decoded is! Map<String, dynamic>) {
        throw CatalogueException('Catalogue returned an invalid response');
      }
      return decoded;
    } on SocketException catch (e) {
      throw CatalogueException(
        'Cannot reach the catalogue server: ${e.message}',
      );
    } on HandshakeException catch (e) {
      throw CatalogueException('TLS connection failed: ${e.message}');
    } on FormatException catch (e) {
      throw CatalogueException('Catalogue response was invalid: ${e.message}');
    } finally {
      client.close(force: true);
    }
  }

  Future<List<CatalogueBook>> search(
    String query, {
    String? topic,
    String? extension,
    int limit = 80,
  }) async {
    final baseUrl = await getBaseUrl();
    final decoded = await _getJsonUri(
      _apiUri(baseUrl, 'api/files', {
        if (query.trim().isNotEmpty) 'q': query.trim(),
        if (topic != null && topic.isNotEmpty) 'topic': topic,
        if (extension != null && extension.isNotEmpty) 'ext': extension,
        'limit': '$limit',
      }),
    );
    final items = decoded['items'];
    if (items is! List) {
      throw CatalogueException('Catalogue returned an invalid response');
    }
    try {
      return items
          .whereType<Map<String, dynamic>>()
          .map(CatalogueBook.fromJson)
          .toList();
    } on TypeError catch (_) {
      throw CatalogueException('Catalogue returned invalid book data');
    }
  }

  Future<File> download(CatalogueBook book) async {
    final baseUrl = await getBaseUrl();
    final uri = _apiUri(baseUrl, 'api/files/${book.id}/download');
    final client = _clientFor(uri);
    try {
      final request = await client.getUrl(uri);
      final response = await request.close();
      if (response.statusCode != 200) {
        throw CatalogueException(
          'Download failed with HTTP ${response.statusCode}',
        );
      }
      final root =
          await getDownloadsDirectory() ??
          await getApplicationDocumentsDirectory();
      final safeName = book.fileName.replaceAll(RegExp(r'[<>:"/\\|?*]'), '_');
      final target = File('${root.path}/$safeName');
      final temporary = File('${target.path}.part');
      final sink = temporary.openWrite();
      await response.pipe(sink);
      if (await target.exists()) await target.delete();
      await temporary.rename(target.path);
      return target;
    } catch (_) {
      rethrow;
    } finally {
      client.close(force: true);
    }
  }
}
