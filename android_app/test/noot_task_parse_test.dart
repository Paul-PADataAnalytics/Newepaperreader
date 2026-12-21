import 'dart:convert';

import 'package:android_app/models/sync_models.dart';
import 'package:android_app/services/noot_task_service.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:http/http.dart' as http;
import 'package:http/testing.dart';
import 'package:shared_preferences/shared_preferences.dart';

Map<String, dynamic> act(String type, Map<String, dynamic> props) => {
  'activityType': type,
  'properties': props,
  'version': '1.0.0',
};

Map<String, dynamic> noot(
  String id,
  List<Map<String, dynamic>> activities, {
  bool deleted = false,
}) => {'id': id, 'activities': activities, 'deleted': deleted, 'version': 1};

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  setUp(
    () => SharedPreferences.setMockInitialValues({
      'noottask_access_token': 'test-token',
    }),
  );

  final noots = [
    noot('parent-1', [
      act('parent-category', {'name': 'Pets', 'colour': '0xFF4CAF50'}),
    ]),
    noot('cat-fish', [
      act('category-definition', {
        'name': 'Fish',
        'colour': '0xFF9C27B0',
        'parent': 'parent-1',
      }),
    ]),
    noot('cat-work', [
      act('category-definition', {'name': 'Work', 'colour': '0xFF000000'}),
    ]),
    // Title + completion in the todo activity itself.
    noot('t1', [
      act('todo', {
        'title': 'Angelfish',
        'priority': 'High',
        'completed': false,
      }),
      act('category-assignment', {'categoryNootId': 'cat-fish'}),
      act('note', {'content': 'Feed\ntwice', 'format': 'markdown'}),
      act('list', {
        'items': [
          {'id': 'sub-1', 'value': 'Morning feed', 'checked': true, 'order': 1},
          {
            'id': 'sub-2',
            'value': 'Evening feed',
            'checked': false,
            'order': 0,
          },
        ],
      }),
      act('schedule', {'startTime': '2026-11-05T12:00:00Z'}),
    ]),
    // Separate title / completion activities win.
    noot('t2', [
      act('todo', {'title': 'old title', 'completed': false}),
      act('title', {'title': 'Report'}),
      act('completion', {'completed': true}),
      act('category-assignment', {'categoryNootId': 'cat-work'}),
    ]),
    // Encrypted note and unknown category.
    noot('t3', [
      act('todo', {'title': 'Secret', 'priority': 'urgent'}),
      act('title', {'title': 'xyz', 'encrypted': true}),
      act('note', {'content': 'ciphertext', 'encrypted': true}),
      act('category-assignment', {'categoryNootId': 'missing'}),
    ]),
    noot('t4', [
      act('todo', {'title': 'Deleted'}),
    ], deleted: true),
    noot('j1', [
      act('journal', {'title': 'Not a todo'}),
    ]),
  ];

  test('parses todos with both title/completion shapes and categories', () {
    final data = parseNootTaskData(noots);
    final byId = {for (final t in data.todos) t.id: t};
    expect(byId.keys.toSet(), {'t1', 't2', 't3'});

    final t1 = byId['t1']!;
    expect(t1.src, kSourceNootTask);
    expect(t1.title, 'Angelfish');
    expect(t1.done, isFalse);
    expect(t1.pri, 'high');
    expect(t1.list, 'Pets / Fish');
    expect(t1.listId, 'cat-fish');
    expect(t1.notes, 'Feed\ntwice');
    expect(t1.notesEditable, isTrue);
    expect(t1.subtasksEditable, isTrue);
    expect(t1.subtasks.map((item) => item.id), ['sub-2', 'sub-1']);
    expect(t1.subtasks.map((item) => item.checked), [false, true]);
    final local = DateTime.utc(2026, 11, 5, 12).toLocal();
    expect(
      t1.due,
      '${local.year}-${local.month.toString().padLeft(2, '0')}-${local.day.toString().padLeft(2, '0')}',
    );

    final t2 = byId['t2']!;
    expect(t2.title, 'Report');
    expect(t2.done, isTrue);
    expect(t2.list, 'Work');
    expect(t2.pri, isNull);
    expect(t2.notes, isNull);

    final t3 = byId['t3']!;
    expect(t3.title, 'Secret');
    expect(t3.notes, isNull);
    expect(t3.notesEditable, isFalse);
    expect(t3.list, kUncategorisedName);
    expect(t3.listId, kUncategorisedId);
    expect(t3.pri, isNull);
  });

  test('lists categories with display names and Uncategorised last', () {
    final cats = parseNootTaskData(noots).categories;
    expect(cats.map((c) => c.name).toList(), [
      'Pets / Fish',
      'Work',
      'Uncategorised',
    ]);
    expect(cats.map((c) => c.id).toList(), [
      'cat-fish',
      'cat-work',
      kUncategorisedId,
    ]);
  });

  test(
    'parses checkbox habits with date-specific receipts, not trackables',
    () {
      final date = DateTime(2026, 11, 5);
      final schedule = act('schedule', {
        'startTime': '2026-01-01T00:30:00Z',
        'recurrence': {
          'frequency': 'weekly',
          'daysOfWeek': [4, 7],
        },
      });
      final title = act('title', {'title': 'Water plants'});
      final completion = act('completion', {'completed': false});
      Map<String, dynamic> receipt(
        String id,
        String date, {
        bool deleted = false,
      }) => noot(id, [
        act('completion_receipt', {'nootId': 'habit', 'completedAt': date}),
      ], deleted: deleted);
      final data = parseNootTaskData([
        ...noots,
        noot('habit', [
          title,
          schedule,
          completion,
          act('category-assignment', {'categoryNootId': 'cat-work'}),
        ]),
        noot('both', [title, schedule, completion, act('todo', {})]),
        noot('quantity', [
          title,
          schedule,
          completion,
          act('trackable', {'target': 5}),
        ]),
        receipt('r1', '2026-11-05T09:00:00'),
        receipt('r2', '2026-11-05T15:00:00'),
        receipt('r3', '2026-11-04T09:00:00', deleted: true),
        receipt('r4', '2026-10-01T09:00:00'),
      ], now: date);
      expect(data.todos.map((t) => t.id), ['t1', 't2', 't3']);
      expect(data.habits.map((h) => h.task.id), ['habit', 'both']);
      final habit = data.habits.first;
      expect(habit.task.list, 'Work');
      expect(habit.weekdays, (1 << 4) | 1);
      expect(habit.completedDays, [20261105]);
      final localStart = DateTime.parse('2026-01-01T00:30:00Z').toLocal();
      expect(
        habit.startDay,
        localStart.year * 10000 + localStart.month * 100 + localStart.day,
      );
      expect(data.historyFrom, 20261023);
    },
  );

  test(
    'changes a nested item by id without changing text, order or siblings',
    () {
      final first = {
        'id': 'a',
        'value': 'Buy milk',
        'checked': false,
        'order': 2,
      };
      final second = {
        'id': 'b',
        'value': 'Buy milk',
        'checked': true,
        'order': 3,
      };
      final activities = [
        act('todo', {'title': 'Groceries'}),
        act('list', {
          'items': [second, first],
        }),
      ];
      final todo = parseNootTaskData([noot('t', activities)]).todos.single;
      expect(todo.checklist.map((i) => i.id), ['a', 'b']);
      expect(TodoItem.fromJson(todo.toJson()).checklist.first.checked, isFalse);
      expect(checklistWithState(activities, 'a', true), [
        second,
        {...first, 'checked': true},
      ]);
      expect(first['checked'], isFalse);
      expect(checklistWithState(activities, 'missing', true), isNull);
      expect(
        checklistWithState(
          [
            act('list', {
              'encrypted': true,
              'items': [first],
            }),
          ],
          'a',
          true,
        ),
        isNull,
      );
    },
  );

  test('keeps recurring todos in Todos when they cannot appear in Daily', () {
    final data = parseNootTaskData([
      noot('legacy', [
        act('todo', {'title': 'Weekly legacy todo'}),
        act('schedule', {
          'recurrence': {
            'frequency': 'weekly',
            'daysOfWeek': [4],
          },
        }),
      ]),
      noot('unsupported', [
        act('title', {'title': 'Unsupported recurrence'}),
        act('todo', {'priority': 'high'}),
        act('completion', {'completed': false}),
        act('schedule', {
          'recurrence': {'frequency': 'custom'},
        }),
      ]),
    ]);
    expect(data.todos.map((t) => t.id), ['legacy', 'unsupported']);
    expect(data.habits, isEmpty);
  });

  test(
    'checklist write-back accepts a wrapped noot and patches only the selected entry',
    () async {
      final first = {'id': 'a', 'value': 'Milk', 'checked': false, 'order': 0};
      final second = {'id': 'b', 'value': 'Eggs', 'checked': false, 'order': 1};
      final requests = <String>[];
      final client = MockClient((r) async {
        requests.add('${r.method} ${r.url.path}');
        if (r.method == 'GET') {
          return http.Response(
            jsonEncode({
              'noot': noot('shop', [
                act('todo', {'title': 'Shop'}),
                act('list', {
                  'items': [first, second],
                  'ordered': true,
                }),
              ]),
            }),
            200,
          );
        }
        expect(jsonDecode(r.body), {
          'properties': {
            'items': [
              first,
              {...second, 'checked': true},
            ],
          },
        });
        return http.Response('{}', 200);
      });
      addTearDown(client.close);
      await NootTaskService.withClient(
        client,
      ).setChecklistItem('shop', 'b', true);
      expect(requests, [
        'GET /api/noots/shop',
        'PATCH /api/noots/shop/activities/list',
      ]);
    },
  );

  test(
    'habit write-back creates, deduplicates and removes a receipt on the selected date',
    () async {
      const day = 20261105;
      Map<String, dynamic>? receipt;
      final writes = <String>[];
      final client = MockClient((r) async {
        final path = r.url.path;
        if (r.method == 'GET' && path == '/api/noots') {
          expect(r.url.queryParameters['activityType'], 'completion_receipt');
          final existing = receipt;
          final noots = <Map<String, dynamic>>[];
          if (existing != null) {
            noots.add(existing);
          }
          return http.Response(
            jsonEncode({
              'noots': noots,
            }),
            200,
          );
        }
        if (r.method == 'GET' && path == '/api/noots/habit') {
          return http.Response(
            jsonEncode({
              'noot': noot('habit', [
                act('title', {'title': 'Water plants'}),
                act('schedule', {
                  'recurrence': {'frequency': 'daily'},
                }),
                act('completion', {'completed': false}),
              ]),
            }),
            200,
          );
        }
        writes.add('${r.method} $path');
        if (r.method == 'POST') {
          final activity = act('completion_receipt', {
            'nootId': 'habit',
            'completedAt': '2026-11-05T12:00:00.000',
          });
          expect(jsonDecode(r.body), {
            'activities': [activity],
          });
          receipt = noot('receipt', [activity]);
          return http.Response('{}', 201);
        }
        expect(r.method, 'DELETE');
        receipt = null;
        return http.Response('', 204);
      });
      addTearDown(client.close);
      final service = NootTaskService.withClient(client);
      await service.setHabitDone('habit', day, true);
      await service.setHabitDone('habit', day, true);
      await service.setHabitDone('habit', day, false);
      await service.setHabitDone('habit', day, false);
      expect(writes, ['POST /api/noots', 'DELETE /api/noots/receipt']);
    },
  );

  test('activitiesWithNotes replaces or appends the note activity', () {
    final withNote = [
      act('todo', {'title': 'A'}),
      act('note', {'content': 'old', 'format': 'markdown'}),
    ];
    final replaced = activitiesWithNotes(withNote, 'new');
    expect(replaced.length, 2);
    expect(replaced[0], withNote[0]);
    expect(replaced[1]['properties'], {'content': 'new', 'format': 'markdown'});
    expect(withNote[1]['properties']['content'], 'old');

    final appended = activitiesWithNotes([
      act('todo', {'title': 'A'}),
    ], 'hello');
    expect(appended.length, 2);
    expect(appended[1]['activityType'], 'note');
    expect(appended[1]['properties'], {
      'content': 'hello',
      'format': 'markdown',
    });

    expect(
      () => activitiesWithNotes([
        act('note', {'content': 'x', 'encrypted': true}),
      ], 'y'),
      throwsA(isA<NootTaskEncryptedException>()),
    );
  });

  test(
    'activitiesWithNotes with empty text removes a plain note and adds none',
    () {
      final todo = act('todo', {'title': 'A'});
      expect(
        activitiesWithNotes([
          todo,
          act('note', {'content': 'old', 'format': 'markdown'}),
        ], ''),
        [todo],
      );
      expect(activitiesWithNotes([todo], ''), [todo]);
      final rich = act('note', {'content': 'old', 'pinned': true});
      expect(activitiesWithNotes([todo, rich], '')[1]['properties'], {
        'content': '',
        'pinned': true,
        'format': 'markdown',
      });
    },
  );

  test('activitiesWithTodoEdit toggles list items without replacing text', () {
    final list = act('list', {
      'items': [
        {'id': 'a', 'value': 'Original text', 'checked': false, 'order': 0},
        {'id': 'b', 'value': 'Keep server value', 'checked': false, 'order': 1},
      ],
      'ordered': true,
    });
    final updated = activitiesWithTodoEdit(
      [
        act('todo', {'title': 'A'}),
        list,
      ],
      subtasks: const [
        TodoSubtask(id: 'a', value: 'Old local text', checked: true),
      ],
    );
    final items = updated[1]['properties']['items'] as List<dynamic>;
    expect(items[0], {
      'id': 'a',
      'value': 'Original text',
      'checked': true,
      'order': 0,
    });
    expect(items[1]['value'], 'Keep server value');
    expect(updated[1]['properties']['ordered'], isTrue);
    expect(
      () => activitiesWithTodoEdit(
        [list],
        subtasks: const [
          TodoSubtask(id: 'missing', value: 'No', checked: true),
        ],
      ),
      throwsA(isA<NootTaskConflictException>()),
    );
    expect(
      () => activitiesWithTodoEdit(
        const [
          <String, dynamic>{
            'activityType': 'todo',
            'properties': {'title': 'A'},
          },
        ],
        subtasks: const [TodoSubtask(id: 'a', value: 'A', checked: true)],
      ),
      throwsA(isA<NootTaskConflictException>()),
    );
  });
}
