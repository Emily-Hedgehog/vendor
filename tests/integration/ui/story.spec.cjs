'use strict';
// Member 5 · story-flow QA (25 cases).
// The story state machine lives only in gameplay/story/flow.js (plain JS), so it is
// tested where it lives: catalog.js + flow.js are loaded into a Node vm context and
// driven through the same Story.next/restore API the browser UI uses. No DOM needed.
//   node --test ui/story.spec.cjs
const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const REPO = process.env.QA_REPO_ROOT || path.resolve(__dirname, '..', '..', '..');
const STORY_DIR = path.join(REPO, 'gameplay', 'story');

function loadStory() {
  // Run the two scripts in this realm's global scope: the objects they create then
  // have native prototypes, so strict deepEqual and reference checks behave normally.
  for (const file of ['catalog.js', 'flow.js']) {
    const source = fs.readFileSync(path.join(STORY_DIR, file), 'utf8');
    vm.runInThisContext(source, { filename: file });
  }
  return { Story: vm.runInThisContext('Story'), catalog: vm.runInThisContext('catalog') };
}

const { Story, catalog } = loadStory();
const clone = value => JSON.parse(JSON.stringify(value));
const now = () => clone(Story.initial());
const seq = (state, events) =>
  events.reduce((current, [event, id, value]) => Story.next(current, event, id, value), state);
const at = (state, area) => Story.next(state, 'move', area);

const BAD_SAVE = /存档不完整或版本不兼容/;

// Ten growth items (四 + 四 + 二) that include all three required items.
const GROWTH_ROUTE = [
  ['take', 'photo_childhood'], ['take', 'paper_drawing'],
  ['take', 'photo_school_gate'], ['take', 'paper_movie_ticket'],
  ['move', 1],
  ['take', 'book_picture_book'], ['take', 'photo_family_dinner'],
  ['take', 'book_recipe'], ['take', 'paper_report_card'],
  ['move', 2],
  ['take', 'book_father_diary'], ['take', 'paper_letter_home'],
];

// The canonical solution order: area 0 → area 1 → area 2 (19 successful solve events).
const SOLVE_ROUTE = [
  ['move', 0],
  ['solve', 'breaker'], ['solve', 'breaker'],
  ['solve', 'music_box'], ['solve', 'music_box'],
  ['solve', 'phone_ringing', '0317'], ['solve', 'photo_changed'],
  ['move', 1],
  ['solve', 'clock_stopped', '0317'],
  ['solve', 'furniture_shift'], ['solve', 'furniture_shift'], ['solve', 'furniture_shift'],
  ['solve', 'radio_auto', '103.7'], ['solve', 'vent_scream'],
  ['move', 2],
  ['solve', 'storage_locked'], ['solve', 'storage_locked'],
  ['solve', 'storage_locked'], ['solve', 'storage_locked', '4726'],
  ['solve', 'emergency_call', '120'],
  ['solve', 'confession_tape'], ['solve', 'confession_tape'],
];

const openBasement = () => seq(now(), [['start'], ...GROWTH_ROUTE, ['down']]);
const allSolved = () => seq(openBasement(), SOLVE_ROUTE);
const escaped = () => Story.next(allSolved(), 'escape');
const rewarded = () => Story.next(escaped(), 'reward');
const stairsUp = () => seq(rewarded(), [['exit'], ['exit']]);

// Collect the requested growth ids in catalog order, moving between rooms as needed.
function growthState(ids) {
  let state = Story.next(now(), 'start');
  for (let area = 0; area < catalog.areas.length; area++) {
    const wanted = ids.filter(id => catalog.areas[area][1].includes(id));
    if (!wanted.length) continue;
    if (state.area !== area) state = Story.next(state, 'move', area);
    for (const id of wanted) state = Story.next(state, 'take', id);
  }
  return state;
}

const ALL_GROWTH = catalog.areas.flatMap(area => area[1]);
const growthWithout = (...ids) => ALL_GROWTH.filter(id => !ids.includes(id));

test('initial state is a fresh version-1 prologue', () => {
  const a = Story.initial();
  const b = Story.initial();
  assert.deepEqual(Object.keys(a).sort(), [
    'area', 'boards', 'chapter', 'distance', 'ending', 'growth', 'lightMs',
    'memories', 'returns', 'reward', 'steps', 'version',
  ]);
  assert.equal(a.version, 1);
  assert.equal(a.chapter, 0);
  assert.equal(a.area, 0);
  assert.equal(a.distance, 4);
  assert.equal(a.lightMs, 0);
  assert.equal(a.reward, 0);
  assert.equal(a.returns, 0);
  assert.equal(a.boards, 0);
  assert.equal(a.ending, null);
  assert.deepEqual(a.growth, []);
  assert.deepEqual(a.memories, []);
  assert.deepEqual(a.steps, {});
  assert.notEqual(a.growth, b.growth, 'mutable arrays must not be shared between saves');
  assert.notEqual(a.memories, b.memories);
  assert.notEqual(a.steps, b.steps);
});

test('start advances only the prologue and prologue ignores every other event', () => {
  const prologue = now();
  const started = Story.next(prologue, 'start');
  assert.equal(started.chapter, 1);
  assert.equal(started.area, 0);
  assert.equal(started.distance, 4);
  assert.equal(prologue.chapter, 0, 'next must not mutate its input');
  assert.strictEqual(Story.next(started, 'start'), started, 'start is idempotent after chapter 1');
  const events = [
    ['take', 'photo_childhood'], ['move', 1], ['down'], ['shot'], ['avoid'], ['solve', 'breaker'],
    ['escape'], ['reward'], ['stay'], ['exit'], ['break'], ['wall'], ['unknown-event'],
  ];
  for (const [event, id, value] of events) {
    assert.strictEqual(Story.next(prologue, event, id, value), prologue, event + ' must be ignored');
  }
});

test('move filters rooms per chapter and resets distance', () => {
  let state = Story.next(now(), 'start');
  state = seq(state, [['shot'], ['shot']]);
  assert.equal(state.distance, 2);
  assert.equal(state.lightMs, 30000);
  const moved = Story.next(state, 'move', 1);
  assert.equal(moved.area, 1);
  assert.equal(moved.distance, 4, 'changing rooms pulls the ghost away');
  assert.equal(moved.lightMs, 30000, 'light is a timer, not a room property');
  assert.strictEqual(Story.next(moved, 'move', 1), moved, 'moving to the current room is a no-op');
  assert.strictEqual(Story.next(moved, 'move', 3), moved, 'room 3 does not exist');
  assert.strictEqual(Story.next(moved, 'move', -1), moved);
  assert.equal(Story.next(moved, 'move', 2).area, 2);

  const prologue = now();
  assert.strictEqual(Story.next(prologue, 'move', 1), prologue);
  const chapter3 = escaped();
  assert.strictEqual(Story.next(chapter3, 'move', 1), chapter3);
  const chapter4 = stairsUp();
  assert.strictEqual(Story.next(chapter4, 'move', 1), chapter4);

  const basement = openBasement();
  assert.equal(basement.area, 0, 'entering the basement always lands in its first room');
  assert.equal(basement.chapter, 2);
  assert.equal(Story.next(basement, 'move', 1).area, 1);
  assert.equal(Story.next(basement, 'move', 2).area, 2);
});

test('take collects only the current room and never duplicates an item', () => {
  let state = Story.next(now(), 'start');
  state = Story.next(state, 'take', 'photo_childhood');
  assert.deepEqual(state.growth, ['photo_childhood']);
  assert.strictEqual(Story.next(state, 'take', 'photo_childhood'), state, 'duplicate pickup is ignored');
  assert.strictEqual(Story.next(state, 'take', 'book_picture_book'), state, 'item from another room');
  assert.strictEqual(Story.next(state, 'take', 'not_an_item'), state);

  state = Story.next(state, 'move', 1);
  state = seq(state, [['take', 'book_picture_book'], ['take', 'photo_family_dinner']]);
  assert.deepEqual(state.growth, ['photo_childhood', 'book_picture_book', 'photo_family_dinner']);
  assert.strictEqual(Story.next(state, 'take', 'photo_school_gate').growth, state.growth,
    'a rejected take returns the very same state and never a copy with extra items');

  const prologue = now();
  assert.strictEqual(Story.next(prologue, 'take', 'photo_childhood'), prologue);
  const basement = openBasement();
  assert.strictEqual(Story.next(basement, 'take', 'book_father_diary'), basement,
    'no growth pickups once the basement has started');
});

test('unlock requires ten growth items plus all three required items', () => {
  const full = growthState(ALL_GROWTH);
  assert.equal(full.growth.length, 12);
  assert.equal(Story.unlock(full), true);

  const tenWithRequired = growthState(ALL_GROWTH.slice(0, 4).concat(ALL_GROWTH.slice(4, 8), ['book_father_diary', 'paper_letter_home']));
  assert.equal(tenWithRequired.growth.length, 10);
  assert.equal(Story.unlock(tenWithRequired), true);
  assert.ok(['photo_childhood', 'book_father_diary', 'paper_letter_home'].every(id => tenWithRequired.growth.includes(id)));

  const tenMissingLetter = growthState(growthWithout('paper_letter_home').slice(0, 10));
  assert.equal(tenMissingLetter.growth.length, 10);
  assert.equal(Story.unlock(tenMissingLetter), false, 'ten items without a required item must not unlock');

  const tenMissingDiary = growthState(growthWithout('book_father_diary').slice(0, 10));
  assert.equal(tenMissingDiary.growth.length, 10);
  assert.equal(tenMissingDiary.growth.includes('book_father_diary'), false);
  assert.equal(Story.unlock(tenMissingDiary), false);

  const nineWithRequired = growthState(growthWithout('paper_report_card').slice(0, 9));
  assert.equal(nineWithRequired.growth.length, 9);
  assert.equal(Story.unlock(nineWithRequired), false, 'all required items but fewer than ten must not unlock');
  assert.equal(Story.unlock(Story.initial()), false);
});

test('down enters the basement only when unlocked and not cornered', () => {
  const lockedDoor = Story.next(now(), 'start');
  assert.strictEqual(Story.next(lockedDoor, 'down'), lockedDoor, 'a locked basement door is a no-op');
  const nine = growthState(growthWithout('photo_old_house', 'book_textbook', 'paper_report_card'));
  assert.equal(nine.growth.length, 9);
  assert.strictEqual(Story.next(nine, 'down'), nine);

  const unlocked = growthState(ALL_GROWTH);
  assert.equal(Story.unlock(unlocked), true);
  const entered = Story.next(unlocked, 'down');
  assert.equal(entered.chapter, 2);
  assert.equal(entered.area, 0);
  assert.equal(entered.distance, 4);
  assert.equal(entered.lightMs, 0);
  assert.deepEqual(entered.growth, unlocked.growth);
  assert.deepEqual(entered.steps, {});
  assert.deepEqual(entered.memories, []);
  assert.strictEqual(Story.next(entered, 'down'), entered, 'the transition happens once');

  let cornered = unlocked;
  for (let i = 0; i < 4; i++) cornered = Story.next(cornered, 'shot');
  assert.equal(cornered.distance, 0);
  assert.equal(cornered.ending, null, 'contact is only fatal in the basement');
  assert.strictEqual(Story.next(cornered, 'down'), cornered, 'the door is blocked at distance 0');
  const backedOff = Story.next(cornered, 'avoid');
  assert.equal(Story.next(backedOff, 'down').chapter, 2);

  const chapterThree = escaped();
  assert.strictEqual(Story.next(chapterThree, 'down'), chapterThree);
  const chapterFour = stairsUp();
  assert.strictEqual(Story.next(chapterFour, 'down'), chapterFour);
});

test('chapter one shots decrement distance and light the scene, avoid resets it', () => {
  const started = Story.next(now(), 'start');
  let state = started;
  for (let remaining = 3; remaining >= 0; remaining--) {
    state = Story.next(state, 'shot');
    assert.equal(state.distance, remaining);
    assert.equal(state.lightMs, 30000, 'every shot relights the scene for 30 seconds');
    assert.equal(state.ending, null, 'chapter one cannot end in the lost ending');
    assert.equal(state.chapter, 1);
  }
  assert.strictEqual(Story.next(state, 'shot'), state, 'no further shots at distance 0');
  const avoided = Story.next(state, 'avoid');
  assert.equal(avoided.distance, 4);
  assert.equal(avoided.lightMs, 30000);
  assert.equal(Story.next(avoided, 'shot').distance, 3);
  const prologue = now();
  assert.strictEqual(Story.next(prologue, 'shot'), prologue);
  const chapterThree = escaped();
  assert.strictEqual(Story.next(chapterThree, 'shot'), chapterThree);
});

test('four shots in the basement produce the lost ending and freeze the state', () => {
  let state = at(openBasement(), 0);
  for (let i = 0; i < 3; i++) state = Story.next(state, 'shot');
  assert.equal(state.distance, 1);
  assert.equal(state.ending, null);
  const lost = Story.next(state, 'shot');
  assert.equal(lost.ending, 'lost');
  assert.equal(lost.distance, 0);
  assert.equal(lost.chapter, 2);
  assert.equal(lost.lightMs, 30000);
  assert.equal(lost.reward, 0);
  assert.deepEqual(lost.memories, []);
  for (const [event, id, value] of [
    ['shot'], ['avoid'], ['move', 1], ['solve', 'breaker'], ['down'], ['escape'], ['reward'],
    ['stay'], ['exit'], ['break'], ['wall'], ['start'], ['take', 'photo_childhood'],
  ]) {
    assert.strictEqual(Story.next(lost, event, id, value), lost, event + ' after an ending is ignored');
  }
});

test('solve is gated by chapter, room, readiness and completion', () => {
  const started = Story.next(now(), 'start');
  assert.strictEqual(Story.next(started, 'solve', 'breaker'), started, 'no solving in chapter one');

  let state = openBasement(); // entrance room is the current room
  assert.equal(state.area, 0);
  assert.strictEqual(Story.next(state, 'solve', 'clock_stopped', '0317'), state, 'task belongs to the corridor');
  assert.strictEqual(Story.next(state, 'solve', 'furniture_shift'), state, 'task belongs to the corridor');
  assert.strictEqual(Story.next(state, 'solve', 'not_a_task'), state);
  state = Story.next(state, 'solve', 'music_box');
  assert.equal(state.steps.music_box, 1);
  assert.equal(Story.done(state, 'music_box'), false);
  assert.equal(Story.count(state, 'music_box'), 1);
  assert.equal(Story.count(state, 'breaker'), 0);

  const corridor = Story.next(state, 'move', 1);
  assert.strictEqual(Story.next(corridor, 'solve', 'breaker'), corridor, 'breaker is an entrance task');
  assert.strictEqual(Story.next(corridor, 'solve', 'furniture_shift'), corridor, 'needs breaker first');
  assert.strictEqual(Story.next(corridor, 'solve', 'radio_auto', '103.7'), corridor, 'needs breaker first');

  const complete = at(Story.next(state, 'solve', 'breaker'), 0);
  const done = Story.next(complete, 'solve', 'breaker');
  assert.equal(Story.done(done, 'breaker'), true);
  assert.strictEqual(Story.next(done, 'solve', 'breaker'), done, 'a completed task cannot be solved again');
  assert.deepEqual(done.memories, ['sound_rainy_argument']);
  assert.equal(Story.ready(done, 'furniture_shift'), true);
  assert.equal(Story.ready(done, 'radio_auto'), true);
});

test('multi-step tasks advance one step at a time and reward exactly once', () => {
  let state = openBasement();
  const first = Story.next(state, 'solve', 'breaker');
  assert.equal(first.steps.breaker, 1);
  assert.equal(Story.done(first, 'breaker'), false);
  assert.deepEqual(first.memories, []);
  const second = Story.next(first, 'solve', 'breaker');
  assert.equal(second.steps.breaker, 2);
  assert.equal(Story.done(second, 'breaker'), true);
  assert.deepEqual(second.memories, ['sound_rainy_argument']);
  assert.strictEqual(Story.next(second, 'solve', 'breaker'), second);

  const boxOne = Story.next(second, 'solve', 'music_box');
  assert.equal(boxOne.steps.music_box, 1);
  assert.strictEqual(Story.next(boxOne, 'solve', 'breaker'), boxOne, 'resolving breaker did not consume music_box');
  const boxTwo = Story.next(boxOne, 'solve', 'music_box');
  assert.deepEqual(boxTwo.memories, ['sound_rainy_argument', 'clue_music_box']);

  let corridor = at(boxTwo, 1);
  for (let n = 1; n <= 3; n++) {
    corridor = Story.next(corridor, 'solve', 'furniture_shift');
    assert.equal(corridor.steps.furniture_shift, n);
    assert.equal(Story.done(corridor, 'furniture_shift'), n === 3);
    if (n < 3) assert.deepEqual(corridor.memories, boxTwo.memories, 'no reward before the last step');
  }
  assert.deepEqual(corridor.memories, ['sound_rainy_argument', 'clue_music_box', 'sound_glass_break']);
  assert.strictEqual(Story.next(corridor, 'solve', 'furniture_shift'), corridor);
});

test('phone dial task accepts only the exact extension code', () => {
  const state = at(openBasement(), 0);
  for (const bad of [undefined, '', '0317 ', ' 0317', '317', '03017', '0317x', 317, '０３１７']) {
    assert.strictEqual(Story.next(state, 'solve', 'phone_ringing', bad), state, 'rejects ' + String(bad));
    assert.equal(Story.count(state, 'phone_ringing'), 0);
    assert.deepEqual(state.memories, []);
  }
  const solved = Story.next(state, 'solve', 'phone_ringing', '0317');
  assert.equal(solved.steps.phone_ringing, 1);
  assert.equal(Story.done(solved, 'phone_ringing'), true);
  assert.deepEqual(solved.memories, ['sound_unanswered_phone']);
  assert.strictEqual(Story.next(solved, 'solve', 'phone_ringing', '0000'), solved);
});

test('clock, radio, storage and emergency tasks require exact string payloads', () => {
  let state = at(openBasement(), 0);
  state = seq(state, [['solve', 'breaker'], ['solve', 'breaker'], ['solve', 'phone_ringing', '0317']]);
  state = Story.next(state, 'move', 1);

  for (const bad of ['317', '03170', 197, '03:17', '0317 ']) {
    assert.strictEqual(Story.next(state, 'solve', 'clock_stopped', bad), state, 'clock rejects ' + String(bad));
  }
  state = Story.next(state, 'solve', 'clock_stopped', '0317');
  assert.equal(state.steps.clock_stopped, 1);
  assert.ok(state.memories.includes('clue_stopped_clock'));

  for (const bad of ['1037', 103.7, '103.70', '103.7 ']) {
    assert.strictEqual(Story.next(state, 'solve', 'radio_auto', bad), state, 'radio rejects ' + String(bad));
  }
  state = Story.next(state, 'solve', 'radio_auto', '103.7');
  assert.equal(state.steps.radio_auto, 1);
  assert.ok(state.memories.includes('sound_reversed_lullaby'));

  state = seq(state, [['solve', 'furniture_shift'], ['solve', 'furniture_shift'], ['solve', 'furniture_shift']]);
  assert.equal(state.steps.furniture_shift, 3);
  state = Story.next(state, 'move', 2);
  state = seq(state, [['solve', 'storage_locked'], ['solve', 'storage_locked'], ['solve', 'storage_locked']]);
  assert.equal(state.steps.storage_locked, 3, 'the three fragments need no code');
  for (const bad of ['4726 ', '04726', 4726, '472', '']) {
    assert.strictEqual(Story.next(state, 'solve', 'storage_locked', bad), state, 'storage rejects ' + String(bad));
  }
  state = Story.next(state, 'solve', 'storage_locked', '4726');
  assert.equal(state.steps.storage_locked, 4);
  assert.ok(state.memories.includes('sound_locked_outside'));

  for (const bad of ['12', 120, '120 ', '0120']) {
    assert.strictEqual(Story.next(state, 'solve', 'emergency_call', bad), state, 'emergency rejects ' + String(bad));
  }
  state = Story.next(state, 'solve', 'emergency_call', '120');
  assert.equal(state.steps.emergency_call, 1);
  assert.ok(state.memories.includes('sound_emergency_dial'));
  assert.equal(state.memories.length, 7, 'breaker, phone, clock, radio, furniture, storage and emergency');
  assert.equal(new Set(state.memories).size, 7);
});

test('dependent anomalies stay locked until their prerequisites are solved', () => {
  let state = openBasement();
  state = Story.next(state, 'move', 1);
  assert.equal(Story.ready(state, 'furniture_shift'), false);
  assert.equal(Story.ready(state, 'radio_auto'), false);
  assert.equal(Story.ready(state, 'vent_scream'), false);
  assert.strictEqual(Story.next(state, 'solve', 'furniture_shift'), state);
  assert.strictEqual(Story.next(state, 'solve', 'radio_auto', '103.7'), state);
  assert.strictEqual(Story.next(state, 'solve', 'vent_scream'), state);

  state = Story.next(state, 'move', 0);
  state = seq(state, [['solve', 'breaker'], ['solve', 'breaker']]);
  assert.equal(Story.ready(state, 'furniture_shift'), true);
  assert.equal(Story.ready(state, 'radio_auto'), true);
  assert.equal(Story.ready(state, 'vent_scream'), false, 'photo_changed is still missing');
  assert.equal(Story.ready(state, 'storage_locked'), false, 'furniture_shift is still missing');
  assert.equal(Story.ready(state, 'emergency_call'), false, 'phone and radio are still missing');

  state = Story.next(state, 'move', 1);
  state = Story.next(state, 'solve', 'furniture_shift');
  assert.equal(state.steps.furniture_shift, 1);
  state = Story.next(state, 'solve', 'radio_auto', '103.7');
  assert.equal(state.steps.radio_auto, 1);
  assert.strictEqual(Story.next(state, 'solve', 'vent_scream'), state, 'photo_changed is still missing');

  state = Story.next(state, 'move', 2);
  assert.strictEqual(Story.next(state, 'solve', 'storage_locked'), state, 'furniture_shift is incomplete');
  assert.strictEqual(Story.next(state, 'solve', 'emergency_call', '120'), state, 'phone_ringing is missing');

  state = Story.next(state, 'move', 0);
  state = Story.next(state, 'solve', 'photo_changed');
  assert.equal(state.steps.photo_changed, 1);
  assert.equal(Story.ready(state, 'vent_scream'), true);
  state = Story.next(state, 'move', 1);
  state = Story.next(state, 'solve', 'vent_scream');
  assert.equal(state.steps.vent_scream, 1);
  state = seq(state, [['solve', 'furniture_shift'], ['solve', 'furniture_shift']]);
  assert.equal(state.steps.furniture_shift, 3);
  state = Story.next(state, 'move', 2);
  assert.equal(Story.ready(state, 'storage_locked'), true, 'breaker and furniture_shift are both done');
  state = Story.next(state, 'solve', 'storage_locked');
  assert.equal(state.steps.storage_locked, 1);
  assert.strictEqual(Story.next(state, 'solve', 'emergency_call', '120'), state, 'phone_ringing is still missing');
  assert.equal(Story.ready(state, 'confession_tape'), false);
});

test('photo anomaly consumes a camera shot and can end the run', () => {
  const state = at(openBasement(), 0); // distance 4
  const solved = Story.next(state, 'solve', 'photo_changed');
  assert.equal(solved.distance, 3);
  assert.equal(solved.lightMs, 30000);
  assert.equal(solved.ending, null);
  assert.equal(solved.steps.photo_changed, 1);
  assert.deepEqual(solved.memories, ['sound_dragging']);
  assert.equal(Story.done(solved, 'photo_changed'), true);

  let atTwo = state;
  atTwo = seq(atTwo, [['shot'], ['shot']]);
  const safe = Story.next(atTwo, 'solve', 'photo_changed');
  assert.equal(safe.distance, 1);
  assert.equal(safe.ending, null);
  assert.equal(safe.steps.photo_changed, 1);

  let atOne = state;
  atOne = seq(atOne, [['shot'], ['shot'], ['shot']]);
  assert.equal(atOne.distance, 1);
  const lost = Story.next(atOne, 'solve', 'photo_changed');
  assert.equal(lost.ending, 'lost');
  assert.equal(lost.distance, 0);
  assert.equal(lost.steps.photo_changed, undefined, 'the fatal photo does not count as solving the anomaly');
  assert.deepEqual(lost.memories, []);
  assert.equal(Story.done(lost, 'photo_changed'), false);
  assert.strictEqual(Story.next(lost, 'solve', 'photo_changed'), lost);
});

test('vent anomaly consumes a camera shot and can end the run', () => {
  let state = at(openBasement(), 0);
  state = seq(state, [['solve', 'breaker'], ['solve', 'breaker'], ['solve', 'photo_changed']]);
  assert.equal(state.distance, 3);
  state = Story.next(state, 'move', 1);
  assert.equal(state.distance, 4, 'walking to the corridor pulls the ghost back to four steps');
  const solved = Story.next(state, 'solve', 'vent_scream');
  assert.equal(solved.distance, 3);
  assert.equal(solved.lightMs, 30000);
  assert.equal(solved.ending, null);
  assert.equal(solved.steps.vent_scream, 1);
  assert.deepEqual(solved.memories, ['sound_rainy_argument', 'sound_dragging', 'sound_scream_cut']);

  let cornered = at(openBasement(), 0);
  cornered = seq(cornered, [['solve', 'breaker'], ['solve', 'breaker'], ['solve', 'photo_changed']]);
  assert.equal(cornered.distance, 3);
  cornered = Story.next(cornered, 'move', 1);
  cornered = seq(cornered, [['shot'], ['shot'], ['shot']]); // distance 4 → 1 in the corridor
  assert.equal(cornered.distance, 1);
  assert.equal(cornered.ending, null);
  const lost = Story.next(cornered, 'solve', 'vent_scream');
  assert.equal(lost.ending, 'lost');
  assert.equal(lost.steps.vent_scream, undefined);
  assert.equal(Story.done(lost, 'vent_scream'), false);
  assert.deepEqual(lost.memories, ['sound_rainy_argument', 'sound_dragging']);
});

test('escape needs the completed basement and resets navigation state', () => {
  let state = at(openBasement(), 0);
  assert.equal(Story.complete(state), false);
  assert.strictEqual(Story.next(state, 'escape'), state);
  assert.equal(Story.next(at(openBasement(), 1), 'escape').chapter, 2, 'incomplete from another room');

  const full = allSolved();
  assert.equal(Story.complete(full), true);
  const done = Story.next(full, 'escape');
  assert.equal(done.chapter, 3);
  assert.equal(done.area, 0);
  assert.equal(done.distance, 4);
  assert.equal(done.lightMs, 0);
  assert.equal(done.reward, 0);
  assert.equal(done.returns, 0);
  assert.equal(done.ending, null);
  assert.deepEqual(done.memories, full.memories);
  assert.deepEqual(done.steps, full.steps);
  assert.deepEqual(done.growth, full.growth);
  assert.equal(Story.complete(done), true);
  assert.strictEqual(Story.next(done, 'escape'), done, 'escape only happens once');
});

test('reward and stay decide the stayed ending', () => {
  const afterEscape = escaped();
  assert.equal(afterEscape.chapter, 3);
  assert.equal(afterEscape.reward, 0);
  assert.strictEqual(Story.next(afterEscape, 'stay'), afterEscape, 'cannot stay before taking the reward');
  const withReward = Story.next(afterEscape, 'reward');
  assert.equal(withReward.reward, 1);
  assert.equal(withReward.chapter, 3);
  assert.equal(withReward.ending, null);
  assert.strictEqual(Story.next(withReward, 'reward'), withReward, 'reward is granted once');
  const stayed = Story.next(withReward, 'stay');
  assert.equal(stayed.ending, 'stayed');
  assert.equal(stayed.chapter, 3);
  assert.equal(stayed.reward, 1);
  for (const [event, id, value] of [['stay'], ['reward'], ['exit'], ['break'], ['wall'], ['escape'], ['avoid']]) {
    assert.strictEqual(Story.next(stayed, event, id, value), stayed, event + ' after the stayed ending');
  }
  const basement = openBasement();
  assert.strictEqual(Story.next(basement, 'reward'), basement, 'no reward in chapter 2');
  const stairs = stairsUp();
  assert.strictEqual(Story.next(stairs, 'reward'), stairs, 'no reward in chapter 4');
});

test('exit must be used twice after the reward to reach the stairs', () => {
  const afterEscape = escaped();
  assert.strictEqual(Story.next(afterEscape, 'exit'), afterEscape, 'exit needs the reward');
  const withReward = Story.next(afterEscape, 'reward');
  const once = Story.next(withReward, 'exit');
  assert.equal(once.chapter, 3);
  assert.equal(once.returns, 1);
  assert.equal(once.reward, 1);
  assert.equal(once.area, 0);
  assert.equal(once.ending, null);
  assert.strictEqual(Story.next(once, 'escape'), once, 'escape is not a chapter-3 transition');
  const twice = Story.next(once, 'exit');
  assert.equal(twice.chapter, 4);
  assert.equal(twice.returns, 2);
  assert.equal(twice.reward, 1);
  assert.equal(twice.area, 0);
  assert.equal(twice.distance, 4);
  assert.equal(twice.lightMs, 0);
  assert.equal(twice.boards, 0);
  assert.equal(twice.ending, null);
  assert.equal(Story.complete(twice), true);
  assert.strictEqual(Story.next(twice, 'exit'), twice);
  assert.equal(Story.next(withReward, 'stay').ending, 'stayed');
});

test('three boards then the wall event produce the trapped ending', () => {
  let state = stairsUp();
  assert.equal(state.chapter, 4);
  assert.equal(state.boards, 0);
  state = Story.next(state, 'break');
  assert.equal(state.boards, 1);
  state = Story.next(state, 'break');
  assert.equal(state.boards, 2);
  assert.strictEqual(Story.next(state, 'wall'), state, 'the wall listens only after three boards');
  state = Story.next(state, 'break');
  assert.equal(state.boards, 3);
  assert.equal(state.ending, null);
  assert.strictEqual(Story.next(state, 'break'), state, 'no fourth board');
  assert.strictEqual(Story.next(state, 'escape'), state);
  const trapped = Story.next(state, 'wall');
  assert.equal(trapped.ending, 'trapped');
  assert.equal(trapped.chapter, 4);
  assert.equal(trapped.boards, 3);
  for (const event of ['break', 'wall', 'exit', 'reward', 'stay', 'escape', 'avoid', 'start']) {
    assert.strictEqual(Story.next(trapped, event), trapped, event + ' after the trapped ending');
  }
  const refused = Story.next(escaped(), 'break');
  assert.strictEqual(refused.boards, 0);
  assert.strictEqual(Story.next(refused, 'wall'), refused);
});

test('a full playthrough solves eleven tasks, escapes, takes the reward and reaches the trapped ending', () => {
  const solved = allSolved();
  assert.equal(solved.chapter, 2);
  assert.equal(solved.ending, null);
  assert.equal(Story.complete(solved), true);
  assert.equal(Story.jobs.length, 11);
  for (const job of Story.jobs) {
    assert.equal(Story.done(solved, job), true, job + ' must be done');
    assert.equal(Story.count(solved, job), catalog.tasks[job].steps.length, job + ' step count');
  }
  const rewards = Story.jobs.map(job => catalog.tasks[job].reward);
  assert.deepEqual(solved.memories, rewards, 'rewards appear in completion order');
  assert.equal(new Set(solved.memories).size, 11);
  assert.equal(solved.distance, 4, 'the last room change pulls the ghost back to four steps');
  assert.equal(solved.lightMs, 30000, 'the vent photo is still lighting the scene');

  const afterEscape = Story.next(solved, 'escape');
  assert.equal(afterEscape.chapter, 3);
  const withReward = Story.next(afterEscape, 'reward');
  assert.equal(withReward.reward, 1);
  const once = Story.next(withReward, 'exit');
  const stairs = Story.next(once, 'exit');
  assert.equal(once.chapter, 3);
  assert.equal(stairs.chapter, 4);
  assert.equal(stairs.returns, 2);
  let boarded = stairs;
  for (let i = 0; i < 3; i++) boarded = Story.next(boarded, 'break');
  assert.equal(boarded.boards, 3);
  const trapped = Story.next(boarded, 'wall');
  assert.equal(trapped.ending, 'trapped');
  assert.deepEqual(trapped.memories, solved.memories);
  assert.deepEqual(Story.restore(JSON.stringify(trapped)), trapped);
});

test('avoid between photos prevents the lost ending and still allows completion', () => {
  let state = at(openBasement(), 0);
  state = seq(state, [['shot'], ['shot'], ['shot']]);
  assert.equal(state.distance, 1);
  state = Story.next(state, 'avoid');
  assert.equal(state.distance, 4);
  assert.equal(state.ending, null);
  assert.equal(state.lightMs, 30000, 'avoiding does not switch off the camera light');
  const solved = seq(state, SOLVE_ROUTE);
  assert.equal(solved.chapter, 2);
  assert.equal(solved.ending, null);
  assert.equal(Story.complete(solved), true);
  assert.equal(solved.memories.length, 11);
  assert.equal(solved.distance, 4);
  assert.equal(Story.next(solved, 'escape').chapter, 3);
});

test('restore round-trips every valid milestone save', () => {
  const started = Story.next(now(), 'start');
  const partialChapterOne = seq(started, [
    ['take', 'photo_childhood'], ['take', 'paper_drawing'], ['move', 1], ['take', 'book_picture_book'], ['shot'],
  ]);
  const unlocked = seq(started, GROWTH_ROUTE);
  const entered = openBasement();
  const partialBasement = seq(entered, [
    ['move', 0], ['solve', 'breaker'], ['solve', 'breaker'], ['solve', 'photo_changed'],
  ]);
  const complete = allSolved();
  const chapterThree = Story.next(complete, 'escape');
  const withReward = Story.next(chapterThree, 'reward');
  const oneExit = Story.next(withReward, 'exit');
  const stairs = Story.next(oneExit, 'exit');
  let boarded = stairs;
  for (let i = 0; i < 2; i++) boarded = Story.next(boarded, 'break');
  let trapped = stairs;
  for (let i = 0; i < 3; i++) trapped = Story.next(trapped, 'break');
  trapped = Story.next(trapped, 'wall');
  const lost = seq(entered, [['move', 0], ['shot'], ['shot'], ['shot'], ['shot']]);
  const milestones = {
    initial: now(), partialChapterOne, unlocked, entered, partialBasement, complete,
    chapterThree, withReward, oneExit, stairs, boarded,
    stayed: Story.next(withReward, 'stay'), lost, trapped,
  };
  for (const [name, value] of Object.entries(milestones)) {
    const restored = Story.restore(JSON.stringify(value));
    assert.deepEqual(restored, value, name + ' must survive a JSON round-trip');
    assert.notStrictEqual(restored, value, name + ' must be a fresh object');
  }
  const shuffled = Object.fromEntries(Object.entries(complete).reverse());
  assert.deepEqual(Story.restore(JSON.stringify(shuffled)), complete, 'key order is irrelevant');
  assert.equal(Story.restore(JSON.stringify(lost)).ending, 'lost');
});

test('restore rebuilds ownership from steps and rejects inconsistent saves', () => {
  const valid = allSolved();
  const reject = (mutate, label) => {
    const value = clone(valid);
    mutate(value);
    assert.throws(() => Story.restore(JSON.stringify(value)), BAD_SAVE, label);
  };

  reject(s => { s.chapter = 2; s.growth = ['photo_childhood']; s.steps = {}; s.memories = []; s.area = 0; s.distance = 4; s.lightMs = 0; },
    'basement without the unlocked growth set');
  reject(s => { s.unlocked = true; }, 'unknown unlock flag must not be trusted');
  reject(s => { s.memories = s.memories.slice(1); }, 'missing reward memory');
  reject(s => { s.memories.push(s.memories[0]); }, 'duplicate reward memory');
  reject(s => { s.memories.push('sound_glass_break'); }, 'extra reward memory');
  reject(s => { s.memories.push('not_a_reward'); }, 'unknown reward');
  reject(s => { s.steps.breaker = 1; }, 'completed step no longer matches memories');
  reject(s => { s.steps.breaker = 0; }, 'zero step count');
  reject(s => { s.steps.breaker = 3; }, 'step count beyond the task length');
  reject(s => { s.steps.unknown_task = 1; }, 'unknown task');
  reject(s => { s.steps.storage_locked = 2; }, 'code step without its fragments');
  reject(s => { s.steps.clock_stopped = 1; s.steps.radio_auto = 1; s.steps.vent_scream = 1;
    s.memories = s.memories.filter(id => !['clue_stopped_clock', 'sound_reversed_lullaby', 'sound_scream_cut'].includes(id)); },
  'done tasks without their rewards');
  reject(s => { s.steps = []; }, 'steps must be an object');
  reject(s => { s.steps = null; }, 'steps cannot be null');
  reject(s => { s.growth = [...s.growth, 'photo_childhood']; }, 'duplicate growth');
  reject(s => { s.growth = ['not_an_item', ...s.growth.slice(1)]; }, 'unknown growth item');
  reject(s => { s.chapter = 5; }, 'chapter out of range');
  reject(s => { s.ending = 'lost'; }, 'lost ending while not at distance 0');
  reject(s => { s.chapter = 3; s.area = 0; s.distance = 0; s.lightMs = 0; s.ending = 'lost'; }, 'lost ending outside the basement');
  reject(s => { s.reward = 1; }, 'reward while still in the basement');
  reject(s => { s.chapter = 3; s.area = 0; s.distance = 4; s.lightMs = 0; s.steps = {}; s.memories = []; },
    'chapter 3 without all tasks complete');
  reject(s => { s.area = 3; }, 'area out of range');

  const chapterOne = seq(now(), [['start'], ...GROWTH_ROUTE]);
  const sneakedSteps = clone(chapterOne);
  sneakedSteps.steps = { breaker: 1 };
  assert.throws(() => Story.restore(JSON.stringify(sneakedSteps)), BAD_SAVE, 'steps before the basement');
  const sneakedMemory = clone(chapterOne);
  sneakedMemory.memories = ['sound_rainy_argument'];
  assert.throws(() => Story.restore(JSON.stringify(sneakedMemory)), BAD_SAVE, 'memories before the basement');

  const freshBasement = seq(now(), [['start'], ...GROWTH_ROUTE, ['down']]);
  assert.deepEqual(Story.restore(JSON.stringify(freshBasement)), freshBasement, 'a clean chapter-2 start is valid');
  const onlyBreaker = structuredClone(freshBasement);
  onlyBreaker.steps = { breaker: 2 };
  onlyBreaker.memories = ['sound_rainy_argument'];
  assert.deepEqual(Story.restore(JSON.stringify(onlyBreaker)), onlyBreaker, 'ownership is rebuilt from completed steps');
  const lying = structuredClone(onlyBreaker);
  lying.memories = [];
  assert.throws(() => Story.restore(JSON.stringify(lying)), BAD_SAVE, 'steps without their earned memory');
});

test('restore rejects malformed, wrong-version and out-of-range saves', () => {
  assert.throws(() => Story.restore('{not json'), SyntaxError);
  for (const raw of ['null', '[]', '{}', '"text"', '123', 'true']) {
    assert.throws(() => Story.restore(raw), BAD_SAVE, raw);
  }
  const base = openBasement();
  for (const key of Object.keys(Story.initial())) {
    const value = clone(base);
    delete value[key];
    assert.throws(() => Story.restore(JSON.stringify(value)), BAD_SAVE, 'missing ' + key);
  }
  const extra = clone(base);
  extra.unlocked = true;
  assert.throws(() => Story.restore(JSON.stringify(extra)), BAD_SAVE, 'extra top-level key');

  const ranges = [
    ['chapter', -1], ['chapter', 5], ['chapter', 1.5], ['chapter', '2'],
    ['area', 3], ['area', -1], ['area', 1.2], ['area', '0'],
    ['reward', 2], ['reward', -1], ['returns', 3], ['returns', -1],
    ['boards', 4], ['boards', -1], ['distance', 5], ['distance', -1],
    ['lightMs', 30001], ['lightMs', -1], ['lightMs', 1.5], ['distance', 1.5],
  ];
  for (const [key, value] of ranges) {
    const tampered = clone(base);
    tampered[key] = value;
    assert.throws(() => Story.restore(JSON.stringify(tampered)), BAD_SAVE, key + '=' + String(value));
  }

  const versionTwo = clone(base);
  versionTwo.version = 2;
  assert.throws(() => Story.restore(JSON.stringify(versionTwo)), BAD_SAVE, 'unsupported version');
  const versionString = clone(base);
  versionString.version = '1';
  assert.throws(() => Story.restore(JSON.stringify(versionString)), BAD_SAVE, 'string version');
  const badEnding = clone(base);
  badEnding.ending = 'unknown';
  assert.throws(() => Story.restore(JSON.stringify(badEnding)), BAD_SAVE, 'unknown ending');
  const endingNumber = clone(base);
  endingNumber.ending = 1;
  assert.throws(() => Story.restore(JSON.stringify(endingNumber)), BAD_SAVE, 'numeric ending');
  const growthNotArray = clone(base);
  growthNotArray.growth = 'photo_childhood';
  assert.throws(() => Story.restore(JSON.stringify(growthNotArray)), BAD_SAVE, 'growth must be an array');
  const stepsArray = clone(base);
  stepsArray.steps = [];
  assert.throws(() => Story.restore(JSON.stringify(stepsArray)), BAD_SAVE, 'steps array');
  const memoriesObject = clone(base);
  memoriesObject.memories = {};
  assert.throws(() => Story.restore(JSON.stringify(memoriesObject)), BAD_SAVE, 'memories object');
});

test('catalog metadata, titles, endings and rewards line up', () => {
  assert.deepEqual(Story.titles, ['报名', '回忆', '封存', '重生', '天堂？地狱？']);
  assert.equal(Story.titles.length, 5);
  assert.deepEqual(Object.keys(Story.ends).sort(), ['lost', 'stayed', 'trapped']);
  assert.equal(Story.ends.lost.length, 9);
  assert.equal(Story.ends.stayed.length, 8);
  assert.equal(Story.ends.trapped.length, 8);
  assert.ok([...Story.ends.lost, ...Story.ends.stayed, ...Story.ends.trapped].every(line => typeof line === 'string' && line.length > 0));
  assert.equal(Story.ends.lost.at(-1), '结局一　魂离');
  assert.equal(Story.ends.stayed.at(-1), '结局三　虚假重生');
  assert.equal(Story.ends.trapped.at(-1), '结局二　永恒囚禁');

  assert.deepEqual(Story.jobs, Object.keys(catalog.tasks));
  assert.equal(Story.jobs.length, 11);
  const rewards = Story.jobs.map(job => catalog.tasks[job].reward);
  assert.equal(new Set(rewards).size, 11, 'every anomaly owns a distinct memory clue');
  for (const id of rewards) assert.ok(Object.hasOwn(catalog.items, id), 'missing reward text: ' + id);
  for (const job of Story.jobs) {
    for (const need of catalog.tasks[job].need) assert.ok(Story.jobs.includes(need), job + ' needs ' + need);
    assert.ok(Array.isArray(catalog.tasks[job].steps) && catalog.tasks[job].steps.length > 0, job + ' has steps');
    if (catalog.tasks[job].code !== null) assert.equal(typeof catalog.tasks[job].code, 'string', job + ' code is a string');
  }

  const growth = catalog.areas.flatMap(area => area[1]);
  assert.equal(catalog.areas.length, 3);
  assert.equal(growth.length, 12);
  assert.equal(new Set(growth).size, 12);
  for (const id of growth) {
    assert.ok(Object.hasOwn(catalog.items, id), 'missing growth text: ' + id);
    assert.ok(!rewards.includes(id), 'growth and memory clues must be disjoint');
  }
  assert.ok(catalog.areas.every(area => area[1].length === 4));
  assert.equal(catalog.minimum, 10);
  assert.ok(catalog.minimum <= growth.length);
  assert.equal(catalog.required.length, 3);
  for (const id of catalog.required) assert.ok(growth.includes(id), 'required item is not growth: ' + id);
  assert.deepEqual(Story.required, catalog.required);

  const roomTasks = catalog.rooms.flatMap(room => room[1]);
  assert.equal(catalog.rooms.length, 3);
  assert.equal(roomTasks.length, 11);
  assert.deepEqual([...roomTasks].sort(), [...Story.jobs].sort());
  assert.equal(Object.keys(Story.initial()).length, 12);
  assert.equal(Story.complete(Story.initial()), false);
  assert.equal(Story.unlock(Story.initial()), false);
  assert.equal(Story.required.every(id => Story.required.includes(id)), true);
});
