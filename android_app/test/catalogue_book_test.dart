import 'package:flutter_test/flutter_test.dart';

import 'package:android_app/models/catalogue_book.dart';

void main() {
  test('parses catalogue metadata and reader formats', () {
    final book = CatalogueBook.fromJson({
      'id': 42,
      'title': 'A Book',
      'filepath': '/home/humble/Author/a-book.epub',
      'filesize': 1234,
      'description': 'Description',
      'publisher': 'Publisher',
      'category': 'Fiction',
      'subject': 'Classics',
      'authors': [
        {'fullname': 'Jane Author'},
      ],
      'topics': [
        {'name': 'Books'},
      ],
      'filetype': {
        'filetypeextension': '.epub',
        'mime_type': 'application/epub+zip',
      },
    });

    expect(book.id, 42);
    expect(book.fileName, 'a-book.epub');
    expect(book.authorLabel, 'Jane Author');
    expect(book.topics, ['Books']);
    expect(book.isReaderSupported, isTrue);
  });

  test('marks unsupported catalogue formats', () {
    final book = CatalogueBook.fromJson({
      'id': 7,
      'title': 'PDF',
      'filepath': '/books/file.pdf',
      'filesize': 10,
      'authors': <dynamic>[],
      'topics': <dynamic>[],
      'filetype': {'filetypeextension': '.pdf'},
    });

    expect(book.isReaderSupported, isFalse);
  });
}
