import 'dart:async';

import 'package:flutter/material.dart';

import '../models/catalogue_book.dart';
import '../services/ble_service.dart';
import '../services/catalogue_service.dart';
import '../widgets/upload_dialog.dart';

class CatalogueScreen extends StatefulWidget {
  const CatalogueScreen({super.key});

  @override
  State<CatalogueScreen> createState() => _CatalogueScreenState();
}

class _CatalogueScreenState extends State<CatalogueScreen> {
  final CatalogueService _catalogue = CatalogueService();
  final TextEditingController _searchController = TextEditingController();
  List<CatalogueBook> _books = [];
  List<String> _topics = [];
  List<String> _extensions = [];
  String? _topicFilter;
  String? _extensionFilter;
  bool _loading = false;
  bool _loadingFilters = false;
  bool _searched = false;
  String? _error;
  int? _downloadingId;
  String _baseUrl = CatalogueService.defaultBaseUrl;

  @override
  void initState() {
    super.initState();
    _loadInitial();
  }

  @override
  void dispose() {
    _searchController.dispose();
    super.dispose();
  }

  Future<void> _loadInitial() async {
    _baseUrl = await _catalogue.getBaseUrl();
    if (mounted) setState(() {});
    await Future.wait([_loadFilters(), _search()]);
  }

  Future<void> _loadFilters() async {
    if (!mounted) return;
    setState(() => _loadingFilters = true);
    try {
      final options = await _catalogue.getFilterOptions();
      if (!mounted) return;
      setState(() {
        _topics = options.topics;
        _extensions = options.extensions;
        if (_topicFilter != null && !_topics.contains(_topicFilter)) {
          _topicFilter = null;
        }
        if (_extensionFilter != null &&
            !_extensions.contains(_extensionFilter)) {
          _extensionFilter = null;
        }
      });
    } catch (e) {
      if (mounted) {
        ScaffoldMessenger.of(
          context,
        ).showSnackBar(SnackBar(content: Text('Could not load filters: $e')));
      }
    } finally {
      if (mounted) setState(() => _loadingFilters = false);
    }
  }

  Future<void> _search() async {
    if (_loading) return;
    setState(() {
      _loading = true;
      _error = null;
      _searched = true;
    });
    try {
      final books = await _catalogue.search(
        _searchController.text,
        topic: _topicFilter,
        extension: _extensionFilter,
      );
      if (mounted) setState(() => _books = books);
    } catch (e) {
      if (mounted) setState(() => _error = '$e');
    } finally {
      if (mounted) setState(() => _loading = false);
    }
  }

  Future<void> _configureServer() async {
    final controller = TextEditingController(text: _baseUrl);
    final value = await showDialog<String>(
      context: context,
      builder: (context) => AlertDialog(
        title: const Text('Catalogue server'),
        content: TextField(
          controller: controller,
          keyboardType: TextInputType.url,
          decoration: const InputDecoration(
            labelText: 'Base URL',
            hintText: CatalogueService.defaultBaseUrl,
          ),
          onSubmitted: (value) => Navigator.pop(context, value),
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.pop(context),
            child: const Text('Cancel'),
          ),
          FilledButton(
            onPressed: () => Navigator.pop(context, controller.text),
            child: const Text('Save'),
          ),
        ],
      ),
    );
    controller.dispose();
    if (value == null) return;
    await _catalogue.setBaseUrl(value);
    _baseUrl = await _catalogue.getBaseUrl();
    await Future.wait([_loadFilters(), _search()]);
  }

  Future<void> _openFilters() async {
    String? topic = _topicFilter;
    String? extension = _extensionFilter;
    final changed = await showDialog<bool>(
      context: context,
      builder: (context) => StatefulBuilder(
        builder: (context, setDialogState) => AlertDialog(
          title: const Text('Catalogue filters'),
          content: SizedBox(
            width: 360,
            child: Column(
              mainAxisSize: MainAxisSize.min,
              children: [
                DropdownMenu<String>(
                  width: 320,
                  menuHeight: 420,
                  enableFilter: true,
                  requestFocusOnTap: true,
                  label: const Text('Topic'),
                  initialSelection: topic,
                  dropdownMenuEntries: [
                    const DropdownMenuEntry(value: '', label: 'All topics'),
                    for (final name in _topics)
                      DropdownMenuEntry(value: name, label: name),
                  ],
                  onSelected: (value) => setDialogState(
                    () => topic = value?.isEmpty ?? true ? null : value,
                  ),
                ),
                const SizedBox(height: 20),
                DropdownButtonFormField<String>(
                  initialValue: extension ?? '',
                  isExpanded: true,
                  decoration: const InputDecoration(
                    labelText: 'File type',
                    border: OutlineInputBorder(),
                  ),
                  items: [
                    const DropdownMenuItem(value: '', child: Text('All types')),
                    for (final ext in _extensions)
                      DropdownMenuItem(
                        value: ext,
                        child: Text(ext.toUpperCase()),
                      ),
                  ],
                  onChanged: (value) =>
                      extension = value == null || value.isEmpty ? null : value,
                ),
              ],
            ),
          ),
          actions: [
            TextButton(
              onPressed: () {
                topic = null;
                extension = null;
                Navigator.pop(context, true);
              },
              child: const Text('Clear all'),
            ),
            TextButton(
              onPressed: () => Navigator.pop(context, false),
              child: const Text('Cancel'),
            ),
            FilledButton(
              onPressed: () => Navigator.pop(context, true),
              child: const Text('Apply'),
            ),
          ],
        ),
      ),
    );
    if (changed != true || !mounted) return;
    setState(() {
      _topicFilter = topic;
      _extensionFilter = extension;
    });
    await _search();
  }

  Future<void> _showBook(CatalogueBook book) async {
    final action = await showDialog<String>(
      context: context,
      builder: (context) => AlertDialog(
        title: Text(book.title),
        content: Column(
          mainAxisSize: MainAxisSize.min,
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            if (book.authorLabel.isNotEmpty) Text(book.authorLabel),
            if (book.subject.isNotEmpty) ...[
              const SizedBox(height: 8),
              Text(book.subject, style: const TextStyle(color: Colors.white54)),
            ],
            if (book.description.isNotEmpty) ...[
              const SizedBox(height: 12),
              Text(
                book.description,
                maxLines: 6,
                overflow: TextOverflow.ellipsis,
              ),
            ],
            const SizedBox(height: 12),
            Text(
              '${book.extension.toUpperCase()} · ${_formatSize(book.fileSize)}',
              style: const TextStyle(color: Colors.white54),
            ),
            if (!book.isReaderSupported) ...[
              const SizedBox(height: 8),
              const Text(
                'Download only: this format is not supported by the reader.',
                style: TextStyle(color: Colors.orangeAccent, fontSize: 12),
              ),
            ],
          ],
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.pop(context),
            child: const Text('Cancel'),
          ),
          FilledButton(
            onPressed: () => Navigator.pop(context, 'download'),
            child: const Text('Download'),
          ),
          if (BleService().isConnected && book.isReaderSupported)
            FilledButton(
              onPressed: () => Navigator.pop(context, 'upload'),
              style: FilledButton.styleFrom(
                backgroundColor: const Color(0xFF00B4D8),
              ),
              child: const Text('Download & upload'),
            ),
        ],
      ),
    );
    if (action == null || !mounted) return;
    await _download(
      book,
      uploadToDevice: action == 'upload' && BleService().isConnected,
    );
  }

  Future<void> _download(
    CatalogueBook book, {
    required bool uploadToDevice,
  }) async {
    setState(() => _downloadingId = book.id);
    try {
      final file = await _catalogue.download(book);
      if (!mounted) return;
      if (uploadToDevice) {
        final ok = await uploadWithProgress(context, file, book.fileName);
        if (!mounted || !ok) return;
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(content: Text('${book.fileName} is on your EPD-Reader')),
        );
      } else {
        ScaffoldMessenger.of(
          context,
        ).showSnackBar(SnackBar(content: Text('Downloaded ${book.fileName}')));
      }
    } catch (e) {
      if (mounted) {
        ScaffoldMessenger.of(
          context,
        ).showSnackBar(SnackBar(content: Text('Download failed: $e')));
      }
    } finally {
      if (mounted) setState(() => _downloadingId = null);
    }
  }

  String _formatSize(int bytes) {
    if (bytes < 1024) return '$bytes B';
    if (bytes < 1024 * 1024) return '${(bytes / 1024).toStringAsFixed(0)} KB';
    return '${(bytes / (1024 * 1024)).toStringAsFixed(1)} MB';
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(
        title: const Text('Network Catalogue'),
        actions: [
          IconButton(
            tooltip: 'Configure catalogue server',
            icon: const Icon(Icons.settings_ethernet),
            onPressed: _configureServer,
          ),
        ],
      ),
      body: Column(
        children: [
          Padding(
            padding: const EdgeInsets.all(16),
            child: Row(
              children: [
                Expanded(
                  child: TextField(
                    controller: _searchController,
                    textInputAction: TextInputAction.search,
                    decoration: const InputDecoration(
                      labelText: 'Search title, author or subject',
                      border: OutlineInputBorder(),
                    ),
                    onSubmitted: (_) => _search(),
                  ),
                ),
                const SizedBox(width: 8),
                IconButton(
                  tooltip: 'Search filters',
                  icon: _loadingFilters
                      ? const SizedBox(
                          width: 24,
                          height: 24,
                          child: CircularProgressIndicator(strokeWidth: 2),
                        )
                      : const Icon(Icons.filter_list),
                  onPressed: _loading || _loadingFilters ? null : _openFilters,
                ),
                const SizedBox(width: 8),
                IconButton(
                  icon: const Icon(
                    Icons.search,
                    size: 32,
                    color: Color(0xFF00B4D8),
                  ),
                  onPressed: _loading ? null : _search,
                ),
              ],
            ),
          ),
          Padding(
            padding: const EdgeInsets.only(left: 16, right: 16, bottom: 8),
            child: Align(
              alignment: Alignment.centerLeft,
              child: Text(
                _baseUrl,
                style: const TextStyle(color: Colors.white38, fontSize: 12),
              ),
            ),
          ),
          if (_topicFilter != null || _extensionFilter != null)
            Padding(
              padding: const EdgeInsets.fromLTRB(16, 0, 16, 8),
              child: Wrap(
                spacing: 8,
                runSpacing: 4,
                children: [
                  if (_topicFilter != null)
                    InputChip(
                      label: Text(_topicFilter!),
                      onDeleted: () {
                        setState(() => _topicFilter = null);
                        _search();
                      },
                    ),
                  if (_extensionFilter != null)
                    InputChip(
                      label: Text(_extensionFilter!.toUpperCase()),
                      onDeleted: () {
                        setState(() => _extensionFilter = null);
                        _search();
                      },
                    ),
                  ActionChip(
                    label: const Text('Clear filters'),
                    onPressed: () {
                      setState(() {
                        _topicFilter = null;
                        _extensionFilter = null;
                      });
                      _search();
                    },
                  ),
                ],
              ),
            ),
          if (_loading) const LinearProgressIndicator(),
          if (_error != null)
            Padding(
              padding: const EdgeInsets.all(12),
              child: Text(
                _error!,
                style: const TextStyle(color: Colors.redAccent),
              ),
            ),
          if (!_loading && _searched && _books.isEmpty && _error == null)
            const Expanded(
              child: Center(child: Text('No catalogue books found.')),
            )
          else
            Expanded(
              child: ListView.builder(
                padding: const EdgeInsets.only(bottom: 20),
                itemCount: _books.length,
                itemBuilder: (context, index) {
                  final book = _books[index];
                  return Card(
                    margin: const EdgeInsets.symmetric(
                      horizontal: 12,
                      vertical: 4,
                    ),
                    child: ListTile(
                      leading: const Icon(
                        Icons.menu_book,
                        color: Color(0xFF00B4D8),
                      ),
                      title: Text(
                        book.title,
                        maxLines: 2,
                        overflow: TextOverflow.ellipsis,
                      ),
                      subtitle: Text(
                        '${book.authorLabel.isEmpty ? book.subject : book.authorLabel}\n'
                        '${book.extension.toUpperCase()} · ${_formatSize(book.fileSize)}'
                        '${book.isReaderSupported ? '' : ' · download only'}',
                        maxLines: 2,
                        overflow: TextOverflow.ellipsis,
                      ),
                      trailing: _downloadingId == book.id
                          ? const SizedBox(
                              width: 20,
                              height: 20,
                              child: CircularProgressIndicator(strokeWidth: 2),
                            )
                          : const Icon(Icons.download),
                      onTap: _downloadingId == null
                          ? () => _showBook(book)
                          : null,
                    ),
                  );
                },
              ),
            ),
        ],
      ),
    );
  }
}
