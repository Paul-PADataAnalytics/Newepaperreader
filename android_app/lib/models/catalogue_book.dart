class CatalogueBook {
  final int id;
  final String title;
  final String filePath;
  final int fileSize;
  final String description;
  final String publisher;
  final String category;
  final String subject;
  final List<String> authors;
  final List<String> topics;
  final String extension;
  final String mimeType;

  const CatalogueBook({
    required this.id,
    required this.title,
    required this.filePath,
    required this.fileSize,
    required this.description,
    required this.publisher,
    required this.category,
    required this.subject,
    required this.authors,
    required this.topics,
    required this.extension,
    required this.mimeType,
  });

  factory CatalogueBook.fromJson(Map<String, dynamic> json) {
    final filePath = (json['filepath'] ?? '') as String;
    final fileType = json['filetype'];
    String extension = '';
    String mimeType = '';
    if (fileType is Map<String, dynamic>) {
      extension = (fileType['filetypeextension'] ?? '') as String;
      mimeType = (fileType['mime_type'] ?? '') as String;
    }
    if (extension.isEmpty) {
      final dot = filePath.lastIndexOf('.');
      if (dot >= 0) extension = filePath.substring(dot);
    }

    List<String> listValue(dynamic value, String field) {
      if (value is! List) return const [];
      return value
          .whereType<Map>()
          .map((item) => item[field]?.toString() ?? '')
          .where((item) => item.isNotEmpty)
          .toList();
    }

    return CatalogueBook(
      id: (json['id'] as num).toInt(),
      title: ((json['title'] ?? '') as String).trim(),
      filePath: filePath,
      fileSize: (json['filesize'] as num?)?.toInt() ?? 0,
      description: (json['description'] ?? '') as String,
      publisher: (json['publisher'] ?? '') as String,
      category: (json['category'] ?? '') as String,
      subject: (json['subject'] ?? '') as String,
      authors: listValue(json['authors'], 'fullname'),
      topics: listValue(json['topics'], 'name'),
      extension: extension.toLowerCase(),
      mimeType: mimeType,
    );
  }

  String get fileName {
    final parts = filePath.split(RegExp(r'[/\\]'));
    return parts.isEmpty ? '$title$extension' : parts.last;
  }

  String get authorLabel => authors.isEmpty ? publisher : authors.join(', ');
  bool get isReaderSupported =>
      const {'.epub', '.txt', '.md', '.rtf'}.contains(extension);
}
