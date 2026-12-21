import 'dart:async';
import 'dart:convert';

import 'package:flutter/foundation.dart';
import 'package:http/http.dart' as http;
import 'package:shared_preferences/shared_preferences.dart';

import '../models/sync_models.dart';
import 'sync_format.dart';
import 'sync_settings.dart';

class NootTaskException implements Exception {
  final String message;
  NootTaskException(this.message);
  @override
  String toString() => message;
}

/// The stored login is missing or could not be refreshed.
class NootTaskAuthException extends NootTaskException {
  NootTaskAuthException([super.message = 'NootTask login required']);
}

class NootTaskNotFoundException extends NootTaskException {
  NootTaskNotFoundException(String id) : super('Noot $id not found');
}

/// The todo's notes are encrypted on the server and cannot be edited here.
class NootTaskEncryptedException extends NootTaskException {
  NootTaskEncryptedException() : super('Notes are encrypted');
}

class NootTaskConflictException extends NootTaskException {
  NootTaskConflictException() : super('Todo checklist changed on the server');
}

class NootTaskChecklistUnavailable extends NootTaskException {
  NootTaskChecklistUnavailable(super.message);
}

/// Todos plus categories derived from one listing of the user's noots.
class NootTaskData {
  final List<TodoItem> todos;
  final List<DailyHabit> habits;
  final int historyFrom;

  /// All categories (sorted), followed by "Uncategorised".
  final List<NootCategory> categories;

  const NootTaskData(
    this.todos,
    this.categories,
    this.habits,
    this.historyFrom,
  );
}

const _priorities = {'low', 'medium', 'high'};

List<Map<String, dynamic>> _activities(Map<String, dynamic> noot) =>
    (noot['activities'] as List<dynamic>? ?? const [])
        .whereType<Map<String, dynamic>>()
        .toList();

bool _isEncrypted(Map<String, dynamic> activity) {
  final p = activity['properties'];
  return p is Map && p['encrypted'] == true;
}

/// Properties of the first non-encrypted activity of [type], or null.
Map<String, dynamic>? _props(List<Map<String, dynamic>> acts, String type) {
  for (final a in acts) {
    if (a['activityType'] != type || _isEncrypted(a)) continue;
    final p = a['properties'];
    if (p is Map<String, dynamic>) return p;
  }
  return null;
}

String _str(dynamic v) => v is String ? v.trim() : '';

String _nootId(String id) => '/api/noots/${Uri.encodeComponent(id)}';

List<Map<String, dynamic>> _listItems(Map<String, dynamic>? list) =>
    (list?['items'] as List<dynamic>? ?? const [])
        .whereType<Map<String, dynamic>>()
        .toList();

int _itemOrder(Map<String, dynamic> item) =>
    item['order'] is int ? item['order'] as int : 0;

int _dayKey(DateTime date) => date.year * 10000 + date.month * 100 + date.day;

/// Receipts follow Daily Log's calendar date, not the date of sync.
(String, int)? _receiptKey(Map<String, dynamic> noot) {
  if (noot['deleted'] == true) return null;
  final receipt = _props(_activities(noot), 'completion_receipt');
  final id = _str(receipt?['nootId']);
  final date = DateTime.tryParse(_str(receipt?['completedAt']))?.toLocal();
  return id.isEmpty || date == null ? null : (id, _dayKey(date));
}

/// Turns the noots returned by `GET /api/noots` into todos and categories.
NootTaskData parseNootTaskData(
  List<Map<String, dynamic>> noots, {
  DateTime? now,
}) {
  final live = noots
      .where((n) => n['deleted'] != true && n['id'] is String)
      .toList();

  final parentNames = <String, String>{};
  for (final n in live) {
    final p = _props(_activities(n), 'parent-category');
    if (p != null) parentNames[n['id'] as String] = _str(p['name']);
  }

  final categoryNames = <String, String>{};
  for (final n in live) {
    final p = _props(_activities(n), 'category-definition');
    if (p == null) continue;
    var name = _str(p['name']);
    if (name.isEmpty) name = 'Unnamed category';
    final parent = parentNames[_str(p['parent'])];
    categoryNames[n['id'] as String] = (parent != null && parent.isNotEmpty)
        ? '$parent / $name'
        : name;
  }

  final todos = <TodoItem>[];
  final habits = <DailyHabit>[];
  final date = now ?? DateTime.now();
  final oldest = _dayKey(DateTime(date.year, date.month, date.day - 13));
  final receipts = <String, Set<int>>{};
  for (final noot in live) {
    final key = _receiptKey(noot);
    if (key != null && key.$2 >= oldest && key.$2 <= _dayKey(date)) {
      (receipts[key.$1] ??= {}).add(key.$2);
    }
  }
  for (final n in live) {
    final acts = _activities(n);
    final todo = _props(acts, 'todo');
    final schedule = _props(acts, 'schedule');
    final recurrence = schedule?['recurrence'];
    final completion = _props(acts, 'completion');
    final titleProps = _props(acts, 'title');
    final rule = recurrence is Map<String, dynamic> ? recurrence : null;
    final frequency = _str(rule?['frequency']);
    final habit =
        const {'daily', 'weekly', 'monthly', 'yearly'}.contains(frequency) &&
        titleProps != null &&
        completion != null &&
        !acts.any((a) => a['activityType'] == 'trackable');
    if (!habit && todo == null) continue;

    var title = _str(titleProps?['title']);
    if (title.isEmpty) title = _str(todo?['title']);
    if (title.isEmpty) title = '(untitled)';

    final done = (completion != null && completion['completed'] is bool)
        ? completion['completed'] as bool
        : todo?['completed'] == true;

    final priRaw = _str(todo?['priority']).toLowerCase();

    final parsedStart = DateTime.tryParse(_str(schedule?['startTime']));
    final start = parsedStart?.toLocal();
    final due = start == null ? null : formatLocalDate(start);

    final hasEncryptedNote = acts.any(
      (a) => a['activityType'] == 'note' && _isEncrypted(a),
    );
    final note = _props(acts, 'note');
    final content = note?['content'];
    final notes = hasEncryptedNote
        ? null
        : (content is String && content.isNotEmpty ? content : null);
    final hasEncryptedList = acts.any(
      (a) => a['activityType'] == 'list' && _isEncrypted(a),
    );
    final list = _props(acts, 'list');
    final subtasks = list == null
        ? <TodoSubtask>[]
        : (list['items'] as List<dynamic>? ?? const [])
              .whereType<Map<String, dynamic>>()
              .map(TodoSubtask.fromJson)
              .toList();
    subtasks.sort((a, b) => a.order.compareTo(b.order));

    var categoryId = kUncategorisedId;
    var categoryName = kUncategorisedName;
    for (final a in acts) {
      if (a['activityType'] != 'category-assignment' || _isEncrypted(a)) {
        continue;
      }
      final p = a['properties'];
      final cid = p is Map ? _str(p['categoryNootId']) : '';
      final name = categoryNames[cid];
      if (name != null) {
        categoryId = cid;
        categoryName = name;
        break;
      }
    }

    final orderedItems = _listItems(_props(acts, 'list'))
      ..sort((a, b) => _itemOrder(a).compareTo(_itemOrder(b)));
    final checklist = orderedItems
        .where(
          (i) =>
              i['id'] is String &&
              _str(i['id']).isNotEmpty &&
              i['value'] is String,
        )
        .map(
          (i) => ChecklistItem(
            i['id'] as String,
            i['value'] as String,
            i['checked'] == true,
          ),
        )
        .toList();

    final task = TodoItem(
      src: kSourceNootTask,
      id: n['id'] as String,
      list: categoryName,
      listId: categoryId,
      title: title,
      done: done,
      due: due,
      pri: _priorities.contains(priRaw) ? priRaw : null,
      notes: notes,
      notesEditable: !hasEncryptedNote,
      subtasks: subtasks,
      subtasksEditable: !hasEncryptedList,
      checklist: checklist,
    );
    if (habit && rule != null) {
      var weekdays = 0;
      final days = rule['daysOfWeek'];
      if (days is List) {
        for (final day in days.whereType<int>().where(
          (d) => d >= 1 && d <= 7,
        )) {
          weekdays |= 1 << (day % 7);
        }
      }
      habits.add(
        DailyHabit(
          task,
          frequency,
          weekdays,
          rule['dayOfMonth'] is int ? rule['dayOfMonth'] as int : 0,
          start == null ? 0 : start.month * 100 + start.day,
          receipts[task.id]?.toList() ?? const [],
          start == null ? 0 : _dayKey(start),
        ),
      );
    } else {
      todos.add(task);
    }
  }

  final categories =
      categoryNames.entries.map((e) => NootCategory(e.key, e.value)).toList()
        ..sort((a, b) => a.name.toLowerCase().compareTo(b.name.toLowerCase()));
  categories.add(const NootCategory(kUncategorisedId, kUncategorisedName));
  return NootTaskData(todos, categories, habits, oldest);
}

/// Updates just the selected item while preserving the rest of the list.
List<Map<String, dynamic>>? checklistWithState(
  List<Map<String, dynamic>> activities,
  String itemId,
  bool checked,
) {
  final items = _listItems(_props(activities, 'list'));
  if (!items.any((i) => i['id'] == itemId)) return null;
  return items
      .map((i) => i['id'] == itemId ? {...i, 'checked': checked} : i)
      .toList();
}

/// Returns a copy of [activities] with the note content set to [text]
/// (appending a markdown note activity if there is none).
List<Map<String, dynamic>> activitiesWithNotes(
  List<Map<String, dynamic>> activities,
  String text,
) {
  if (activities.any((a) => a['activityType'] == 'note' && _isEncrypted(a))) {
    throw NootTaskEncryptedException();
  }

  final out = <Map<String, dynamic>>[];
  var replaced = false;
  for (final a in activities) {
    if (!replaced && a['activityType'] == 'note') {
      final props = Map<String, dynamic>.from(
        a['properties'] as Map? ?? const {},
      );
      // Clearing the notes removes a plain note activity entirely, so the
      // noot ends up as if it never had notes.
      if (text.isEmpty &&
          props.keys.every((k) => k == 'content' || k == 'format')) {
        replaced = true;
        continue;
      }
      props['content'] = text;
      props.putIfAbsent('format', () => 'markdown');
      out.add({...a, 'properties': props});
      replaced = true;
    } else {
      out.add(a);
    }
  }
  if (!replaced && text.isNotEmpty) {
    out.add({
      'activityType': 'note',
      'properties': {'content': text, 'format': 'markdown'},
      'version': '1.0.0',
    });
  }
  return out;
}

List<Map<String, dynamic>> activitiesWithTodoEdit(
  List<Map<String, dynamic>> activities, {
  String? notes,
  List<TodoSubtask>? subtasks,
}) {
  var result = notes == null
      ? activities
      : activitiesWithNotes(activities, notes);
  if (subtasks == null) return result;
  if (result.any((a) => a['activityType'] == 'list' && _isEncrypted(a))) {
    throw NootTaskEncryptedException();
  }
  var replaced = false;
  final serverIds = <String>{};
  final byId = {for (final item in subtasks) item.id: item};
  result = result.map((activity) {
    if (replaced || activity['activityType'] != 'list') return activity;
    replaced = true;
    final props = Map<String, dynamic>.from(
      activity['properties'] as Map? ?? const {},
    );
    final serverItems = (props['items'] as List<dynamic>? ?? const [])
        .whereType<Map<String, dynamic>>()
        .toList();
    serverIds.addAll(
      serverItems
          .map((item) => item['id']?.toString() ?? '')
          .where((id) => id.isNotEmpty),
    );
    props['items'] = serverItems.map((item) {
      final local = byId[item['id']?.toString() ?? ''];
      if (local == null) return item;
      return {...item, 'checked': local.checked};
    }).toList();
    return {...activity, 'properties': props};
  }).toList();
  if (!replaced || byId.keys.any((id) => !serverIds.contains(id))) {
    throw NootTaskConflictException();
  }
  return result;
}

/// Client for the NootTask REST API (login, todos, note updates).
class NootTaskService {
  static final NootTaskService _instance = NootTaskService.withClient(
    http.Client(),
  );
  factory NootTaskService() => _instance;
  @visibleForTesting
  NootTaskService.withClient(this._client);

  static const String _kUser = 'noottask_username';
  static const String _kAccess = 'noottask_access_token';
  static const String _kRefresh = 'noottask_refresh_token';
  static const Duration timeout = Duration(seconds: 20);
  static const int _pageSize = 200;

  final http.Client _client;
  Future<String>? _refreshing;

  /// Username of the stored login, or null when logged out.
  final ValueNotifier<String?> loggedInUser = ValueNotifier(null);

  Future<SharedPreferences> get _prefs => SharedPreferences.getInstance();

  /// Loads the stored login into [loggedInUser].
  Future<bool> isLoggedIn() async {
    final p = await _prefs;
    final ok = (p.getString(_kRefresh) ?? '').isNotEmpty;
    loggedInUser.value = ok ? p.getString(_kUser) : null;
    return ok;
  }

  Future<String?> storedUsername() async => (await _prefs).getString(_kUser);

  Future<Uri> _uri(String path, [Map<String, String>? query]) async {
    final base = await SyncSettings().getNootTaskUrl();
    return Uri.parse('$base$path').replace(queryParameters: query);
  }

  String _errorFrom(http.Response r, String fallback) {
    try {
      final j = jsonDecode(r.body);
      if (j is Map && j['error'] is String) return j['error'] as String;
    } catch (_) {}
    return '$fallback (HTTP ${r.statusCode})';
  }

  Future<void> login(String username, String password) async {
    final r = await _client
        .post(
          await _uri('/api/auth/login'),
          headers: {'Content-Type': 'application/json'},
          body: jsonEncode({'username': username, 'password': password}),
        )
        .timeout(timeout);
    if (r.statusCode != 200) {
      throw NootTaskException(_errorFrom(r, 'Login failed'));
    }
    final j = jsonDecode(r.body) as Map<String, dynamic>;
    final access = _str(j['accessToken']);
    final refresh = _str(j['refreshToken']);
    if (access.isEmpty || refresh.isEmpty) {
      throw NootTaskException('Login failed: no token returned');
    }
    final p = await _prefs;
    await p.setString(_kUser, username);
    await p.setString(_kAccess, access);
    await p.setString(_kRefresh, refresh);
    loggedInUser.value = username;
  }

  Future<void> logout() => _dropTokens();

  Future<void> _dropTokens() async {
    final p = await _prefs;
    await p.remove(_kAccess);
    await p.remove(_kRefresh);
    loggedInUser.value = null;
  }

  Future<String> _refreshToken() =>
      _refreshing ??= _doRefresh().whenComplete(() => _refreshing = null);

  Future<String> _doRefresh() async {
    final p = await _prefs;
    final refresh = p.getString(_kRefresh) ?? '';
    if (refresh.isEmpty) throw NootTaskAuthException();
    final r = await _client
        .post(
          await _uri('/api/auth/refresh'),
          headers: {'Content-Type': 'application/json'},
          body: jsonEncode({'refreshToken': refresh}),
        )
        .timeout(timeout);
    if (r.statusCode == 400 || r.statusCode == 401 || r.statusCode == 403) {
      await _dropTokens();
      throw NootTaskAuthException();
    }
    if (r.statusCode != 200) {
      throw NootTaskException(_errorFrom(r, 'Token refresh failed'));
    }
    final j = jsonDecode(r.body) as Map<String, dynamic>;
    final access = _str(j['accessToken']);
    if (access.isEmpty) throw NootTaskAuthException();
    await p.setString(_kAccess, access);
    final newRefresh = _str(j['refreshToken']);
    if (newRefresh.isNotEmpty) await p.setString(_kRefresh, newRefresh);
    return access;
  }

  Future<http.Response> _send(String method, Uri uri, {Object? body}) async {
    final p = await _prefs;
    var token = p.getString(_kAccess) ?? '';
    if (token.isEmpty) {
      if ((p.getString(_kRefresh) ?? '').isEmpty) throw NootTaskAuthException();
      token = await _refreshToken();
    }
    Future<http.Response> attempt(String t) {
      final req = http.Request(method, uri)
        ..headers['Authorization'] = 'Bearer $t';
      if (body != null) {
        req.headers['Content-Type'] = 'application/json';
        req.body = jsonEncode(body);
      }
      return _client.send(req).then(http.Response.fromStream).timeout(timeout);
    }

    var r = await attempt(token);
    if (r.statusCode == 401) {
      r = await attempt(await _refreshToken());
      if (r.statusCode == 401) {
        await _dropTokens();
        throw NootTaskAuthException();
      }
    }
    return r;
  }

  /// Every (non-deleted) noot of the user.
  Future<List<Map<String, dynamic>>> fetchNoots({String? activityType}) async {
    final all = <Map<String, dynamic>>[];
    for (var offset = 0; ; offset += _pageSize) {
      final query = {'limit': '$_pageSize', 'offset': '$offset'};
      if (activityType != null) {
        query['activityType'] = activityType;
      }
      final r = await _send(
        'GET',
        await _uri('/api/noots', query),
      );
      if (r.statusCode != 200) {
        throw NootTaskException(_errorFrom(r, 'Could not load todos'));
      }
      final page =
          ((jsonDecode(r.body) as Map<String, dynamic>)['noots']
                      as List<dynamic>? ??
                  const [])
              .whereType<Map<String, dynamic>>()
              .toList();
      all.addAll(page);
      if (page.length < _pageSize) break;
    }
    return all;
  }

  Future<NootTaskData> fetchData() async =>
      parseNootTaskData(await fetchNoots());

  Future<List<TodoItem>> fetchTodos() async => (await fetchData()).todos;

  Future<List<NootCategory>> fetchCategories() async =>
      (await fetchData()).categories;

  Future<Map<String, dynamic>> _fetchNoot(String id) async {
    final r = await _send('GET', await _uri(_nootId(id)));
    if (r.statusCode == 404) throw NootTaskNotFoundException(id);
    if (r.statusCode != 200) {
      throw NootTaskException(_errorFrom(r, 'Could not load noot'));
    }
    final body = jsonDecode(r.body) as Map<String, dynamic>;
    final wrapped = body['noot'];
    final noot = wrapped is Map<String, dynamic> ? wrapped : body;
    if (noot['deleted'] == true) throw NootTaskNotFoundException(id);
    if (noot['activities'] is! List) {
      throw const FormatException('Noot response is missing activities');
    }
    return noot;
  }

  Future<void> setChecklistItem(String id, String itemId, bool checked) async {
    final path = _nootId(id);
    final activities = _activities(await _fetchNoot(id));
    final lists = activities.where((a) => a['activityType'] == 'list');
    if (lists.isEmpty || _isEncrypted(lists.first)) {
      throw NootTaskChecklistUnavailable('Checklist is missing or encrypted');
    }
    final items = checklistWithState(activities, itemId, checked);
    if (items == null) {
      throw NootTaskChecklistUnavailable('Checklist item no longer exists');
    }
    final patch = await _send(
      'PATCH',
      await _uri('$path/activities/list'),
      body: {
        'properties': {'items': items},
      },
    );
    if (patch.statusCode != 200) {
      throw NootTaskException(_errorFrom(patch, 'Could not save checklist'));
    }
  }

  Future<void> setHabitDone(String id, int day, bool done) async {
    final receipts = await fetchNoots(activityType: 'completion_receipt');
    final matches = receipts.where((n) => _receiptKey(n) == (id, day));
    if (done) {
      if (matches.isNotEmpty) return;
      final noot = await _fetchNoot(id);
      if (parseNootTaskData([noot]).habits.isEmpty) {
        throw NootTaskChecklistUnavailable(
          'Noot is no longer a recurring habit',
        );
      }
      final date = DateTime(day ~/ 10000, day ~/ 100 % 100, day % 100, 12);
      final r = await _send(
        'POST',
        await _uri('/api/noots'),
        body: {
          'activities': [
            {
              'activityType': 'completion_receipt',
              'properties': {
                'nootId': id,
                'completedAt': date.toIso8601String(),
              },
              'version': '1.0.0',
            },
          ],
        },
      );
      if (r.statusCode != 201) {
        throw NootTaskException(_errorFrom(r, 'Could not complete habit'));
      }
    } else {
      for (final receipt in matches) {
        final r = await _send(
          'DELETE',
          await _uri(_nootId(receipt['id'] as String)),
        );
        if (r.statusCode != 204 && r.statusCode != 404) {
          throw NootTaskException(
            _errorFrom(r, 'Could not undo habit completion'),
          );
        }
      }
    }
  }

  /// Replaces the notes of todo [id] with [text].
  Future<void> updateNotes(String id, String text) async {
    await updateTodo(id, notes: text);
  }

  /// Applies a note edit and/or checked-state edit while preserving all other
  /// NootTask activities and server-side checklist metadata.
  Future<void> updateTodo(
    String id, {
    String? notes,
    List<TodoSubtask>? subtasks,
  }) async {
    final activities = activitiesWithTodoEdit(
      _activities(await _fetchNoot(id)),
      notes: notes,
      subtasks: subtasks,
    );
    final put = await _send(
      'PUT',
      await _uri(_nootId(id)),
      body: {'id': id, 'activities': activities},
    );
    if (put.statusCode == 404) throw NootTaskNotFoundException(id);
    if (put.statusCode != 200) {
      throw NootTaskException(_errorFrom(put, 'Could not save notes'));
    }
  }
}
