'use strict';
// Member 5 · browser UI QA (20 cases) for the gameplay/story prototype.
// Runs against the real page loaded from file://; no server, no WebView, no browser download.
//   NODE_PATH=<repo>/.tools/node_modules node --test ui/ui.spec.cjs
// QA_EDGE_PATH overrides the browser executable (default: Microsoft Edge, stable channel).
const { test, before, after } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { pathToFileURL } = require('node:url');
const { chromium } = require('playwright-core');

const REPO = process.env.QA_REPO_ROOT || path.resolve(__dirname, '..', '..', '..');
const PAGE_URL = pathToFileURL(path.join(REPO, 'gameplay', 'story', 'index.html')).href;
const EDGE = process.env.QA_EDGE_PATH || 'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe';
// Same keys as game.js: desktop prefix only when the WebView bridge is present, which it is not under file://.
const AUTO_KEY = 'old-house.v1.auto';
const MANUAL_KEY = 'old-house.v1.manual';
const VIEWPORT = { width: 1280, height: 800 };

let browser;
before(async () => {
  browser = await chromium.launch({ executablePath: EDGE, headless: true, args: ['--no-sandbox'] });
});
after(async () => { await browser?.close(); });

// ---------- page helpers ----------

async function openPage(t, options = {}) {
  const context = await browser.newContext({ viewport: options.viewport || VIEWPORT });
  const page = await context.newPage();
  t.after(async () => { await context.close(); });
  const errors = [];
  page.on('pageerror', error => errors.push(String(error)));
  await page.goto(PAGE_URL);
  return { context, page, errors };
}

const state = page => page.evaluate(() => s);

function saved(page, key) {
  return page.evaluate(storageKey => {
    const raw = localStorage.getItem(storageKey);
    return raw === null ? null : JSON.parse(raw);
  }, key);
}

const text = (page, selector) => page.locator(selector).first().textContent();

// Click a data-act control inside the active overlay when there is one, otherwise in the page.
// Overlay buttons are the only clickable ones because game.js marks the rest of #ui inert.
async function act(page, action) {
  const overlay = await page.locator('#ui .scrim').count() > 0;
  const selector = (overlay ? '#ui .scrim ' : '#ui ') + '[data-act="' + action + '"]';
  await page.locator(selector).first().click();
}

async function seedAuto(page, data) {
  await page.evaluate(([key, raw]) => localStorage.setItem(key, raw), [AUTO_KEY, JSON.stringify(data)]);
  await page.reload();
}

// Build a valid save with the prototype's own state machine, so seeds never drift from the catalog.
async function build(page, events) {
  return page.evaluate(list => {
    let value = Story.initial();
    for (const [event, id, argument] of list) value = Story.next(value, event, id, argument);
    return value;
  }, events);
}

// Open a fresh page, seed the autosave slot with a state built from `events`, reload and press 继续游戏.
async function seededPage(t, events) {
  const { page, errors } = await openPage(t);
  await seedAuto(page, await build(page, events));
  await act(page, 'continue');
  return { page, errors };
}

async function takeItem(page, id) {
  await act(page, `find:${id}`);
  await act(page, `take:${id}`);
}

function rows(page) {
  return page.locator('#ui .journal .entry').evaluateAll(nodes => nodes.map(node => ({
    act: node.dataset.act,
    name: node.querySelector('span') ? node.querySelector('span').textContent : '',
    tag: node.querySelector('b') ? node.querySelector('b').textContent : '',
    received: node.classList.contains('received'),
  })));
}

function waitToast(page, expected) {
  return page.waitForFunction(value => document.getElementById('toast').textContent === value, expected, { timeout: 5000 });
}

// The ending typewriter accepts Space/Enter to reveal each line; keep pressing until the end buttons appear.
async function reachEndingButtons(page) {
  for (let attempt = 0; attempt < 260; attempt++) {
    if (await page.locator('#ui .black .actions button').count()) return;
    await page.keyboard.press('Space');
    await page.waitForTimeout(20);
  }
  throw new Error('ending action buttons did not appear');
}

async function importViaChooser(page, data) {
  const buffer = Buffer.from(typeof data === 'string' ? data : JSON.stringify(data), 'utf8');
  const [chooser] = await Promise.all([page.waitForEvent('filechooser'), act(page, 'import')]);
  await chooser.setFiles({ name: 'old-house-save.json', mimeType: 'application/json', buffer });
}

// ---------- state fixtures (events fed to Story.next, matching catalog.js) ----------

// Ten growth items (four + four + two) including all three required ones; ends in room 3 (卧室).
const GROWTH_10 = [
  ['take', 'photo_childhood'], ['take', 'paper_drawing'],
  ['take', 'photo_school_gate'], ['take', 'paper_movie_ticket'],
  ['move', 1],
  ['take', 'book_picture_book'], ['take', 'photo_family_dinner'],
  ['take', 'book_recipe'], ['take', 'paper_report_card'],
  ['move', 2],
  ['take', 'book_father_diary'], ['take', 'paper_letter_home'],
];
// Remaining two growth items, also in room 3.
const GROWTH_12 = [...GROWTH_10, ['take', 'book_textbook'], ['take', 'photo_old_house']];

// Solving ten of eleven anomalies (stops before confession_tape). Starts in the entrance (area 0).
const SOLVE_10 = [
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
];

const basement = [...GROWTH_10, ['down']];
const almostComplete = [['start'], ...basement, ...SOLVE_10];

// ---------- 20 UI cases ----------

test('01 menu shows its controls and the sound toggle flips the setting', async t => {
  const { page, errors } = await openPage(t);

  assert.equal(await text(page, '#ui .menu h1'), '旧宅');
  for (const action of ['new', 'continue', 'load', 'help']) {
    assert.equal(await page.locator(`#ui .menu [data-act="${action}"]`).count(), 1, action + ' button');
    assert.equal(await page.locator(`#ui .menu [data-act="${action}"]`).isVisible(), true);
  }
  assert.equal(await page.locator('#ui .menu [data-act="continue"]').isDisabled(), true);
  const footer = await text(page, '#ui footer');
  assert.ok(footer.includes('尚无自动存档'), 'empty autosave is reported');
  assert.equal(await page.evaluate(() => document.body.dataset.room), 'outside');
  assert.equal(await page.evaluate(() => document.getElementById('view').width), 1600, 'menu backdrop is painted');

  assert.ok((await text(page, '#ui [data-act="sound"]')).includes('声音开'));
  assert.equal(await page.evaluate(() => Sound.enabled), true);
  await act(page, 'sound');
  assert.ok((await text(page, '#ui [data-act="sound"]')).includes('声音关'));
  assert.equal(await page.evaluate(() => Sound.enabled), false);
  await act(page, 'help');
  await act(page, 'close');
  assert.ok((await text(page, '#ui [data-act="sound"]')).includes('声音关'), 'sound setting survives a re-render');
  assert.equal(await page.evaluate(() => Sound.enabled), false);
  await act(page, 'sound');
  assert.equal(await page.evaluate(() => Sound.enabled), true);
  assert.deepEqual(errors, []);
});

test('02 new game asks before overwriting an existing autosave', async t => {
  const { page, errors } = await openPage(t);
  await act(page, 'new');
  assert.equal((await state(page)).chapter, 0, 'no autosave means no confirmation dialog');
  await act(page, 'start');
  await takeItem(page, 'photo_childhood');
  assert.equal((await saved(page, AUTO_KEY)).chapter, 1);
  assert.deepEqual((await saved(page, AUTO_KEY)).growth, ['photo_childhood']);

  await page.reload();
  const footer = await text(page, '#ui footer');
  assert.ok(footer.includes('自动存档') && footer.includes('第一章 · 回忆'), footer);
  assert.equal(await page.locator('#ui [data-act="continue"]').isDisabled(), false);

  await act(page, 'new');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '重新报名？');
  await act(page, 'close');
  assert.equal(await page.locator('#ui .scrim').count(), 0);
  assert.equal(await text(page, '#ui .menu h1'), '旧宅');
  let auto = await saved(page, AUTO_KEY);
  assert.equal(auto.chapter, 1, 'cancelling keeps the old autosave');
  assert.deepEqual(auto.growth, ['photo_childhood']);

  await act(page, 'new');
  await act(page, 'fresh');
  const fresh = await state(page);
  assert.equal(fresh.chapter, 0);
  assert.deepEqual(fresh.growth, []);
  assert.equal(await text(page, '#ui .narrative h2'), '报名游戏测试');
  auto = await saved(page, AUTO_KEY);
  assert.equal(auto.chapter, 0, 'confirming overwrites the autosave');
  assert.deepEqual(auto.growth, []);
  assert.deepEqual(errors, []);
});

test('03 accepting the invitation enters chapter one and writes the autosave', async t => {
  const { page, errors } = await openPage(t);
  await act(page, 'new');
  assert.equal(await text(page, '#ui header .kicker'), '引子　/　报名');
  assert.equal(await text(page, '#ui .narrative h2'), '报名游戏测试');
  assert.equal((await state(page)).chapter, 0);

  await act(page, 'start');
  const started = await state(page);
  assert.equal(started.chapter, 1);
  assert.equal(started.area, 0);
  assert.deepEqual(started.steps, {});
  assert.deepEqual(started.memories, []);
  assert.equal(await text(page, '#ui header .kicker'), '第一章　/　回忆');
  assert.equal(await text(page, '#ui .hero .left .kicker'), '一楼　/　01');
  assert.equal(await text(page, '#ui .hero .left h2'), '走廊');
  assert.equal(await text(page, '#ui .journal h3'), '成长资料');
  assert.equal(await text(page, '#ui .journal .bar span'), '0 / 12');
  assert.deepEqual(await page.locator('#ui .journal .tabs button').allTextContents(), ['走廊', '起居室', '卧室']);
  assert.equal(await page.locator('#ui .journal [data-act="down"]').isDisabled(), true, 'door is locked at 0 items');
  assert.equal(await page.locator('#ui [data-act="shot"]').isDisabled(), false);
  assert.equal(await page.locator('#ui [data-act="avoid"]').isDisabled(), true, 'already at distance four');
  const footer = await text(page, '#ui footer');
  assert.ok(footer.includes('停步连拍会引来亡灵') && footer.includes('余光已灭'));

  const auto = await saved(page, AUTO_KEY);
  assert.equal(auto.chapter, 1);
  assert.equal(auto.area, 0);
  assert.deepEqual(auto.steps, {});
  assert.deepEqual(auto.memories, []);
  assert.deepEqual(errors, []);
});

test('04 journal tabs filter room entries and mark required growth items', async t => {
  const { page, errors } = await seededPage(t, [
    ['start'], ['take', 'photo_childhood'], ['take', 'paper_drawing'],
    ['move', 1], ['take', 'book_picture_book'],
  ]);
  assert.equal(await text(page, '#ui .hero .left h2'), '起居室');
  assert.equal(await text(page, '#ui .hero .left .kicker'), '一楼　/　02');
  assert.equal(await page.locator('#ui .journal .tabs button.cur').textContent(), '起居室');
  assert.equal(await text(page, '#ui .journal .bar span'), '3 / 12');
  let list = await rows(page);
  assert.deepEqual(list.map(row => row.name), ['翻旧的连环画', '年夜饭', '手抄菜谱', '成绩单']);
  assert.deepEqual(list.map(row => row.tag), ['已收录', '拾取', '拾取', '拾取']);
  assert.deepEqual(list.map(row => row.received), [true, false, false, false]);

  await act(page, 'move:0');
  assert.equal(await text(page, '#ui .hero .left h2'), '走廊');
  assert.equal(await text(page, '#ui .hero .left .kicker'), '一楼　/　01');
  assert.equal(await page.locator('#ui .journal .tabs button.cur').textContent(), '走廊');
  list = await rows(page);
  assert.deepEqual(list.map(row => row.name), ['童年的合影', '蜡笔画', '校门口的留影', '电影票根']);
  assert.deepEqual(list.map(row => row.tag), ['已收录', '已收录', '拾取', '拾取']);
  assert.deepEqual(list.map(row => row.received), [true, true, false, false]);

  await act(page, 'move:2');
  assert.equal(await text(page, '#ui .hero .left h2'), '卧室');
  assert.equal(await text(page, '#ui .hero .left .kicker'), '一楼　/　03');
  list = await rows(page);
  assert.deepEqual(list.map(row => row.name), ['父亲的日记', '写满笔记的课本', '未寄出的家书', '老宅旧影']);
  assert.deepEqual(list.map(row => row.tag), ['必需', '拾取', '必需', '拾取']);
  assert.deepEqual(list.map(row => row.received), [false, false, false, false]);
  assert.equal(await text(page, '#ui .journal .bar span'), '3 / 12', 'changing rooms never changes the count');
  assert.deepEqual(errors, []);
});

test('05 taking an item shows its transcript, records growth and prevents duplicates', async t => {
  const { page, errors } = await seededPage(t, [['start']]);
  assert.equal(await text(page, '#ui .journal .bar span'), '0 / 12');

  await act(page, 'find:paper_drawing');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '蜡笔画');
  assert.ok((await text(page, '#ui .scrim .panel .small')).includes('成长资料　/　尚未收录'));
  assert.ok((await text(page, '#ui .scrim .panel .paper p')).includes('画上有三个人'));
  assert.equal(await page.locator('#ui .scrim [data-act="take:paper_drawing"]').count(), 1);
  assert.equal(await page.locator('#ui .scrim [data-act="close"]').textContent(), '放回原处');
  assert.equal((await state(page)).growth.length, 0, 'opening the item does not collect it');
  await act(page, 'close');

  await act(page, 'find:paper_drawing');
  await act(page, 'take:paper_drawing');
  assert.equal(await page.locator('#ui .scrim').count(), 0, 'taking closes the item sheet');
  let live = await state(page);
  assert.deepEqual(live.growth, ['paper_drawing']);
  assert.equal(await text(page, '#toast'), '已收录　蜡笔画');
  let list = await rows(page);
  assert.equal(list[1].act, 'find:paper_drawing');
  assert.equal(list[1].tag, '已收录');
  assert.equal(list[1].received, true);
  assert.equal(await text(page, '#ui .journal .bar span'), '1 / 12');
  assert.deepEqual((await saved(page, AUTO_KEY)).growth, ['paper_drawing']);

  await act(page, 'find:paper_drawing');
  assert.ok((await text(page, '#ui .scrim .panel .small')).includes('成长资料　/　已收录'));
  assert.equal(await page.locator('#ui .scrim [data-act^="take:"]').count(), 0, 'an owned item has no take control');
  assert.equal(await page.locator('#ui .scrim [data-act="close"]').textContent(), '返回');
  await act(page, 'close');
  assert.equal((await state(page)).growth.length, 1);

  await act(page, 'bag');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '物品夹');
  assert.ok((await text(page, '#ui .scrim .panel .small')).includes('成长资料 1 / 12'));
  assert.equal(await page.locator('#ui .scrim .bag [data-act^="view:"]').count(), 1);
  assert.equal(await page.locator('#ui .scrim .bag [data-act="view:paper_drawing"]').textContent(), '蜡笔画');
  await act(page, 'view:paper_drawing');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '蜡笔画');
  assert.equal(await page.locator('#ui .scrim [data-act^="take:"]').count(), 0);
  await act(page, 'close');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '物品夹', 'closing an item returns to the bag it came from');
  await act(page, 'close');
  assert.equal(await page.locator('#ui .scrim').count(), 0);
  assert.equal((await state(page)).growth.length, 1);
  assert.deepEqual(errors, []);
});

test('06 basement door unlocks only with ten growth items including all required ones', async t => {
  const { page, errors } = await openPage(t);
  await act(page, 'new');
  await act(page, 'start');

  for (const id of ['photo_childhood', 'paper_drawing', 'photo_school_gate', 'paper_movie_ticket']) await takeItem(page, id);
  await act(page, 'move:1');
  for (const id of ['book_picture_book', 'photo_family_dinner', 'book_recipe', 'paper_report_card']) await takeItem(page, id);
  await act(page, 'move:2');
  await takeItem(page, 'book_father_diary');
  await takeItem(page, 'book_textbook');

  let live = await state(page);
  assert.equal(live.growth.length, 10);
  assert.equal(await page.locator('#ui .journal [data-act="down"]').isDisabled(), true, 'ten items without every required item is not enough');
  let tip = await text(page, '#ui .journal .hint');
  assert.ok(tip.includes('至少收集 10 份。还缺必需品 未寄出的家书。'), tip);
  assert.equal(await text(page, '#ui .journal .bar span'), '10 / 12');

  await takeItem(page, 'paper_letter_home');
  live = await state(page);
  assert.equal(live.growth.length, 11);
  for (const id of ['photo_childhood', 'book_father_diary', 'paper_letter_home']) assert.ok(live.growth.includes(id), id);
  assert.equal(await page.locator('#ui .journal [data-act="down"]').isDisabled(), false);
  assert.equal(await text(page, '#ui .journal .hint'), '资料已齐，地下室的门开了。');
  assert.equal(await text(page, '#ui .journal .bar span'), '11 / 12');
  let auto = await saved(page, AUTO_KEY);
  assert.equal(auto.chapter, 1, 'only the door unlock changed; the basement is entered with the down button');
  assert.equal(auto.growth.length, 11);
  await act(page, 'down');
  live = await state(page);
  assert.equal(live.chapter, 2);
  assert.equal(live.area, 0);
  assert.deepEqual(errors, []);
});

test('07 entering the basement shows the eleven-clue journal with locked anomalies', async t => {
  const { page, errors } = await seededPage(t, [['start'], ...GROWTH_10]);
  assert.equal(await text(page, '#ui .hero .left h2'), '卧室');
  assert.equal(await text(page, '#ui .journal .bar span'), '10 / 12');
  assert.equal(await page.locator('#ui .journal [data-act="down"]').isDisabled(), false);
  assert.equal(await text(page, '#ui .journal .hint'), '资料已齐，地下室的门开了。');

  await act(page, 'down');
  const entered = await state(page);
  assert.equal(entered.chapter, 2);
  assert.equal(entered.area, 0);
  assert.equal(entered.distance, 4);
  assert.equal(entered.lightMs, 0);
  assert.deepEqual(entered.steps, {});
  assert.deepEqual(entered.memories, []);
  assert.equal(await text(page, '#ui header .kicker'), '第二章　/　封存');
  assert.equal(await text(page, '#ui .hero .left .kicker'), '地下室　/　01');
  assert.equal(await text(page, '#ui .hero .left h2'), '入口');
  assert.equal(await text(page, '#ui .journal h3'), '声音记忆');
  assert.equal(await text(page, '#ui .journal .bar span'), '0 / 11');
  assert.deepEqual(await page.locator('#ui .journal .tabs button').allTextContents(), ['入口', '走廊', '储藏间']);
  let list = await rows(page);
  assert.deepEqual(list.map(row => row.name), ['电闸损坏', '走调的八音盒', '电话持续响起', '墙上照片发生变化']);
  assert.deepEqual(list.map(row => row.tag), ['0 / 2', '0 / 2', '0 / 1', '0 / 1']);
  assert.deepEqual(list.map(row => row.received), [false, false, false, false]);
  assert.equal(await page.locator('#ui .journal [data-act="escape"]').isDisabled(), true);
  assert.ok((await text(page, '#ui .journal .hint')).startsWith('先处理可操作的异常'));
  assert.equal((await saved(page, AUTO_KEY)).chapter, 2);

  await act(page, 'move:1');
  assert.equal(await text(page, '#ui .hero .left h2'), '走廊');
  list = await rows(page);
  assert.deepEqual(list.map(row => row.name), ['时钟停止转动', '家具自行位移', '收音机自动播放', '通风管里的惨叫声']);
  assert.deepEqual(list.map(row => row.tag), ['0 / 1', '未解锁', '未解锁', '未解锁']);

  await act(page, 'move:2');
  assert.equal(await text(page, '#ui .hero .left h2'), '储藏间');
  list = await rows(page);
  assert.deepEqual(list.map(row => row.name), ['储藏室门被锁住', '没有拨完的求救电话', '空转的录音机']);
  assert.deepEqual(list.map(row => row.tag), ['未解锁', '未解锁', '未解锁']);
  assert.equal((await state(page)).distance, 4, 'switching basement rooms is not a ghost move');
  assert.deepEqual(errors, []);
});

test('08 a two-step repair resolves an anomaly, unlocks dependents and stores its clue', async t => {
  const { page, errors } = await seededPage(t, [['start'], ...basement]);
  await act(page, 'move:1');
  let list = await rows(page);
  assert.equal(list.find(row => row.act === 'task:furniture_shift').tag, '未解锁');

  await act(page, 'task:furniture_shift');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '暂时无法处理');
  assert.ok((await text(page, '#ui .scrim .panel .paper')).includes('电闸损坏'));
  assert.equal(await page.locator('#ui .scrim [data-act^="solve:"]').count(), 0, 'a locked anomaly has no solve control');
  await act(page, 'close');

  await act(page, 'move:0');
  await act(page, 'task:breaker');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '电闸损坏');
  assert.equal(await text(page, '#ui .scrim .panel .eyebrow'), '步骤 01 / 02');
  assert.ok((await text(page, '#ui .scrim .panel .paper')).includes('先到入口工具架上找备用保险丝'));
  await act(page, 'solve:breaker');
  assert.equal(await text(page, '#ui .scrim .panel .eyebrow'), '步骤 02 / 02');
  assert.ok((await text(page, '#ui .scrim .panel .paper')).includes('把备用保险丝装回电闸箱'));
  let live = await state(page);
  assert.equal(live.steps.breaker, 1, 'the first step does not complete the anomaly');
  assert.deepEqual(live.memories, [], 'no reward before the second step');

  await act(page, 'solve:breaker');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '雨夜争吵');
  assert.ok((await text(page, '#ui .scrim .panel .small')).includes('声音记忆　/　录音转写'));
  assert.equal(await page.locator('#ui .scrim [data-act="play:sound_rainy_argument"]').count(), 1);
  assert.equal(await page.locator('#ui .scrim [data-act^="take:"]').count(), 0, 'memory clues arrive through repairs, not pickup');
  live = await state(page);
  assert.equal(live.steps.breaker, 2);
  assert.deepEqual(live.memories, ['sound_rainy_argument']);
  let auto = await saved(page, AUTO_KEY);
  assert.equal(auto.steps.breaker, 2);
  assert.deepEqual(auto.memories, ['sound_rainy_argument']);

  await act(page, 'close');
  list = await rows(page);
  const broken = list.find(row => row.act === 'task:breaker');
  assert.equal(broken.tag, '已收录');
  assert.equal(broken.received, true);
  assert.equal(await text(page, '#ui .journal .bar span'), '1 / 11');
  await act(page, 'task:breaker');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '雨夜争吵', 'an owned row opens the saved clue');
  await act(page, 'play:sound_rainy_argument');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '雨夜争吵', 'replaying keeps the sheet open');
  await act(page, 'close');

  await act(page, 'move:1');
  list = await rows(page);
  assert.equal(list.find(row => row.act === 'task:furniture_shift').tag, '0 / 3', 'breaker unlocks furniture_shift');
  assert.equal(list.find(row => row.act === 'task:radio_auto').tag, '0 / 1', 'breaker unlocks radio_auto');
  assert.equal(list.find(row => row.act === 'task:vent_scream').tag, '未解锁', 'vent_scream still needs photo_changed');
  assert.deepEqual(errors, []);
});

test('09 a wrong dial code is rejected and the correct code reveals a memory clue', async t => {
  const { page, errors } = await seededPage(t, [['start'], ...basement]);
  await act(page, 'task:phone_ringing');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '电话持续响起');
  assert.equal(await page.locator('#ui .scrim #code').count(), 1);

  await page.fill('#ui .scrim #code', '1234');
  await act(page, 'solve:phone_ringing');
  assert.equal(await text(page, '#toast'), '数值不对。再检查一下周围的线索。');
  assert.equal(await page.locator('#ui .scrim #code').count(), 1, 'the code sheet stays open after a wrong code');
  let live = await state(page);
  assert.deepEqual(live.steps, {});
  assert.deepEqual(live.memories, []);

  await page.fill('#ui .scrim #code', '0317');
  await page.press('#ui .scrim #code', 'Enter');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '无人接听的电话');
  assert.ok((await text(page, '#ui .scrim .panel .small')).includes('声音记忆　/　录音转写'));
  assert.equal(await page.locator('#ui .scrim [data-act="play:sound_unanswered_phone"]').count(), 1);
  live = await state(page);
  assert.equal(live.steps.phone_ringing, 1);
  assert.deepEqual(live.memories, ['sound_unanswered_phone']);
  const auto = await saved(page, AUTO_KEY);
  assert.equal(auto.steps.phone_ringing, 1);
  assert.deepEqual(auto.memories, ['sound_unanswered_phone']);

  await act(page, 'close');
  const row = (await rows(page)).find(entry => entry.act === 'task:phone_ringing');
  assert.equal(row.tag, '已收录');
  assert.equal(row.received, true);
  assert.equal(await text(page, '#ui .journal .bar span'), '1 / 11');
  assert.deepEqual(errors, []);
});

test('10 a photo anomaly spends a camera step and lights the scene until backing away', async t => {
  const { page, errors } = await seededPage(t, [['start'], ...basement]);
  await act(page, 'task:photo_changed');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '墙上照片发生变化');
  assert.ok((await text(page, '#ui .scrim .panel .paper')).includes('举起相机对准那幅变化的合影'));
  assert.ok((await text(page, '#ui .scrim .panel .small')).includes('此动作会消耗一次拍照'));
  await act(page, 'solve:photo_changed');

  assert.equal(await text(page, '#ui .scrim .panel h2'), '走廊里的拖拽声');
  let live = await state(page);
  assert.equal(live.steps.photo_changed, 1);
  assert.deepEqual(live.memories, ['sound_dragging']);
  assert.equal(live.distance, 3, 'the anomaly solved and spent one camera step');
  assert.equal(live.lightMs, 30000);
  assert.equal(await page.locator('#ui .scrim [data-act^="take:"]').count(), 0);
  await act(page, 'close');

  live = await state(page);
  assert.equal(await page.evaluate(() => document.body.classList.contains('lit')), true);
  assert.match(await text(page, '#ui #light'), /^余光 (30|29) 秒$/);
  assert.ok((await text(page, '#ui footer')).includes('相距 3 步'));
  assert.ok((await text(page, '#ui footer')).includes('最近一张照片'));
  assert.equal(await page.locator('#ui [data-act="avoid"]').isDisabled(), false);

  const before = live.lightMs;
  await act(page, 'avoid');
  live = await state(page);
  assert.equal(live.distance, 4, 'backing away restores the gap');
  assert.ok(live.lightMs > 0, 'backing away does not turn the light off');
  assert.equal(await text(page, '#toast'), '你离开原地，脚步声渐渐远了。');
  assert.equal(await page.locator('#ui [data-act="avoid"]').isDisabled(), true);
  assert.ok((await text(page, '#ui footer')).includes('停步连拍会引来亡灵'));
  assert.equal(await text(page, '#ui .journal .bar span'), '1 / 11');
  await page.waitForTimeout(600);
  assert.ok((await state(page)).lightMs < before, 'the light countdown runs while the journal is open');
  assert.deepEqual(errors, []);
});

test('11 escape and pause keys toggle the pause sheet without touching progress', async t => {
  const { page, errors } = await seededPage(t, [['start'], ['take', 'photo_childhood'], ['take', 'paper_drawing']]);
  const snapshot = await state(page);

  await page.keyboard.press('Escape');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '暂停');
  const pauseActions = await page.locator('#ui .scrim [data-act]').evaluateAll(nodes => nodes.map(node => node.dataset.act));
  assert.deepEqual(pauseActions, ['close', 'bag', 'store', 'load', 'export', 'help', 'home']);
  await page.keyboard.press('p');
  assert.equal(await page.locator('#ui .scrim').count(), 0, 'P closes an open pause sheet');
  assert.deepEqual(await state(page), snapshot);

  await page.keyboard.press('p');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '暂停');
  await page.keyboard.press('Escape');
  assert.equal(await page.locator('#ui .scrim').count(), 0);

  await page.keyboard.press('Escape');
  await act(page, 'close');
  assert.equal(await page.locator('#ui .scrim').count(), 0, 'the continue button resumes the game');
  assert.equal(await text(page, '#ui .hero .left h2'), '走廊');

  await page.evaluate(() => window.dispatchEvent(new Event('blur')));
  assert.equal(await text(page, '#ui .scrim .panel h2'), '暂停', 'losing focus opens the pause sheet');
  assert.deepEqual(await state(page), snapshot);
  await page.keyboard.press('Escape');
  assert.equal(await page.locator('#ui .scrim').count(), 0);
  assert.deepEqual(await state(page), snapshot);
  assert.deepEqual(errors, []);
});

test('12 the manual save slot snapshots progress and load restores it over later play', async t => {
  const { page, errors } = await seededPage(t, [['start'], ['take', 'photo_childhood']]);
  await takeItem(page, 'paper_drawing');
  let live = await state(page);
  assert.deepEqual(live.growth, ['photo_childhood', 'paper_drawing']);

  await page.keyboard.press('Escape');
  await act(page, 'store');
  assert.equal(await text(page, '#toast'), '当前进度已保存到手动槽。');
  let manual = await saved(page, MANUAL_KEY);
  assert.deepEqual(manual.growth, ['photo_childhood', 'paper_drawing']);
  await page.keyboard.press('Escape');
  assert.equal(await page.locator('#ui .scrim').count(), 0);

  await takeItem(page, 'photo_school_gate');
  live = await state(page);
  assert.equal(live.growth.length, 3);
  assert.equal((await saved(page, AUTO_KEY)).growth.length, 3, 'pickups keep autosaving');
  assert.equal((await saved(page, MANUAL_KEY)).growth.length, 2, 'the manual slot is untouched by later play');

  await page.keyboard.press('Escape');
  await act(page, 'load');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '读取存档');
  const autoButton = page.locator('#ui .scrim [data-act="restore:auto"]');
  const manualButton = page.locator('#ui .scrim [data-act="restore:manual"]');
  assert.equal(await autoButton.isDisabled(), false);
  assert.equal(await manualButton.isDisabled(), false);
  assert.ok((await autoButton.textContent()).includes('自动存档　第一章'), await autoButton.textContent());
  assert.ok((await manualButton.textContent()).includes('手动存档　第一章'), await manualButton.textContent());
  await act(page, 'restore:manual');

  assert.equal(await page.locator('#ui .scrim').count(), 0);
  live = await state(page);
  assert.deepEqual(live.growth, ['photo_childhood', 'paper_drawing'], 'the manual slot rolls back the third item');
  assert.deepEqual((await saved(page, AUTO_KEY)).growth, ['photo_childhood', 'paper_drawing'], 'loading re-checkpoints the autosave');
  assert.deepEqual((await saved(page, MANUAL_KEY)).growth, ['photo_childhood', 'paper_drawing']);
  assert.equal(await text(page, '#ui .journal .bar span'), '2 / 12');
  const list = await rows(page);
  assert.equal(list.find(row => row.act === 'find:photo_school_gate').tag, '拾取');
  assert.deepEqual(errors, []);
});

test('13 export downloads the current progress as a JSON save', async t => {
  const { page, errors } = await seededPage(t, [
    ['start'], ['take', 'photo_childhood'], ['take', 'paper_drawing'],
    ['move', 1], ['take', 'book_picture_book'],
  ]);
  await page.keyboard.press('Escape');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '暂停');

  const [download] = await Promise.all([page.waitForEvent('download'), act(page, 'export')]);
  assert.equal(download.suggestedFilename(), '旧宅-存档.json');
  const file = await download.path();
  const exported = JSON.parse(fs.readFileSync(file, 'utf8'));
  const live = await state(page);
  assert.equal(exported.version, 1);
  assert.deepEqual(exported, live, 'the file is the complete current state');
  assert.equal(exported.chapter, 1);
  assert.equal(exported.area, 1);
  assert.deepEqual(exported.growth, ['photo_childhood', 'paper_drawing', 'book_picture_book']);
  assert.equal(await text(page, '#ui .scrim .panel h2'), '暂停', 'export keeps the pause sheet open');
  assert.deepEqual(errors, []);
});

test('14 JSON import restores valid progress and rejects malformed or ending saves', async t => {
  const { page, errors } = await seededPage(t, [['start'], ['take', 'photo_childhood']]);
  await page.keyboard.press('Escape');
  await act(page, 'load');
  const valid = await build(page, [
    ['start'], ['take', 'photo_childhood'], ['take', 'paper_drawing'],
    ['move', 1], ['take', 'book_picture_book'],
  ]);
  await importViaChooser(page, valid);
  await waitToast(page, '已恢复章节与物品。');
  let live = await state(page);
  assert.equal(live.area, 1);
  assert.equal(live.chapter, 1);
  assert.deepEqual(live.growth, ['photo_childhood', 'paper_drawing', 'book_picture_book']);
  assert.deepEqual(await saved(page, AUTO_KEY), live, 'a successful import updates the autosave');
  assert.equal(await text(page, '#ui .hero .left h2'), '起居室');
  assert.equal(await page.locator('#ui .scrim').count(), 0);

  await page.keyboard.press('Escape');
  await act(page, 'load');
  await importViaChooser(page, '{ definitely not a save');
  await waitToast(page, '无法读取这份存档。当前进度未改变。');
  assert.deepEqual(await state(page), live, 'malformed JSON leaves progress untouched');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '读取存档');

  const endingSave = await build(page, [
    ['start'], ...basement, ...SOLVE_10,
    ['solve', 'confession_tape'], ['solve', 'confession_tape'],
    ['escape'], ['reward'], ['exit'], ['exit'], ['break'], ['break'], ['break'], ['wall'],
  ]);
  assert.equal(endingSave.ending, 'trapped', 'fixture is a structurally valid save that carries an ending');
  await importViaChooser(page, endingSave);
  await waitToast(page, '无法读取这份存档。当前进度未改变。');
  assert.deepEqual(await state(page), live, 'ending saves are not importable');
  assert.equal(await page.locator('#ui .scrim [data-act="import"]').count(), 1, 'failed imports keep the load sheet open');
  await act(page, 'close');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '暂停', 'closing load returns to pause');
  assert.deepEqual(errors, []);
});

test('15 corrupt or tampered autosaves are ignored and their slots are disabled', async t => {
  const { page, errors } = await openPage(t);
  await page.evaluate(key => localStorage.setItem(key, '{ definitely not json'), AUTO_KEY);
  await page.reload();

  assert.ok((await text(page, '#ui footer')).includes('尚无自动存档'));
  assert.equal(await page.locator('#ui [data-act="continue"]').isDisabled(), true, 'continue is disabled for an unreadable autosave');
  await act(page, 'load');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '读取存档');
  const autoRow = page.locator('#ui .scrim [data-act="restore:auto"]');
  assert.equal(await autoRow.isDisabled(), true);
  assert.ok((await autoRow.textContent()).includes('暂无可用记录'));
  assert.equal(await page.locator('#ui .scrim [data-act="restore:manual"]').isDisabled(), true, 'there is no manual save either');
  assert.equal(await page.locator('#ui .scrim [data-act="import"]').isDisabled(), false, 'import stays available as a recovery path');
  await act(page, 'close');

  const tampered = {
    version: 1, chapter: 2, area: 0, growth: ['photo_childhood'], steps: {}, memories: [],
    distance: 4, lightMs: 0, reward: 0, returns: 0, boards: 0, ending: null,
  };
  await seedAuto(page, tampered);
  assert.ok((await text(page, '#ui footer')).includes('尚无自动存档'), 'a save that fails validation is not offered');
  assert.equal(await page.locator('#ui [data-act="continue"]').isDisabled(), true);

  const valid = await build(page, [['start'], ['take', 'paper_drawing']]);
  await seedAuto(page, valid);
  assert.equal(await page.locator('#ui [data-act="continue"]').isDisabled(), false, 'a valid save is offered again');
  assert.ok((await text(page, '#ui footer')).includes('自动存档'));
  assert.deepEqual(errors, [], 'corrupt storage must not surface as an uncaught page error');
});

test('16 keyboard shortcuts open the bag, take a photo and back away', async t => {
  const { page, errors } = await seededPage(t, [['start'], ...GROWTH_12]);
  assert.equal((await state(page)).growth.length, 12);

  await page.keyboard.press('b');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '物品夹');
  assert.ok((await text(page, '#ui .scrim .panel .small')).includes('成长资料 12 / 12'));
  assert.equal(await page.locator('#ui .scrim .bag [data-act^="view:"]').count(), 12);
  const opened = await state(page);
  await page.keyboard.press('k');
  assert.deepEqual(await state(page), opened, 'shortcuts do not reach the game while a sheet is open');
  await page.keyboard.press('r');
  assert.deepEqual(await state(page), opened);
  await page.keyboard.press('Escape');
  assert.equal(await page.locator('#ui .scrim').count(), 0);

  await page.keyboard.press('k');
  let live = await state(page);
  assert.equal(live.distance, 3);
  assert.equal(live.lightMs, 30000);
  assert.equal(await page.evaluate(() => document.body.classList.contains('flash')), true, 'K flashes the viewfinder');
  assert.ok((await text(page, '#ui #light')).includes('余光'));
  assert.ok((await text(page, '#ui footer')).includes('相距 3 步'));
  assert.equal(await page.locator('#ui [data-act="avoid"]').isDisabled(), false);

  await page.keyboard.press('r');
  live = await state(page);
  assert.equal(live.distance, 4);
  assert.equal(live.ending, null);
  assert.equal(await text(page, '#toast'), '你离开原地，脚步声渐渐远了。');
  assert.ok((await text(page, '#ui footer')).includes('停步连拍会引来亡灵'));
  assert.equal(await page.locator('#ui [data-act="avoid"]').isDisabled(), true);
  assert.equal((await saved(page, AUTO_KEY)).distance, 4, 'the short cut went through the normal autosaving change path');
  assert.deepEqual(errors, []);
});

test('17 four photos in the basement trigger the lost ending and retry returns safely', async t => {
  const { page, errors } = await seededPage(t, [['start'], ...basement]);
  for (let shot = 0; shot < 4; shot++) await page.keyboard.press('k');
  await page.waitForSelector('#ui .black');

  let live = await state(page);
  assert.equal(live.ending, 'lost');
  assert.equal(live.chapter, 2);
  assert.equal(live.distance, 0);
  assert.equal(await page.locator('#world').isHidden(), true, 'the ending hides the painted world');
  assert.equal(await page.locator('#ui .black').evaluate(node => getComputedStyle(node).backgroundColor), 'rgb(0, 0, 0)');
  const auto = await saved(page, AUTO_KEY);
  assert.equal(auto.ending, null, 'an ending is never written into the autosave');
  assert.equal(auto.chapter, 2);

  await reachEndingButtons(page);
  assert.equal(await text(page, '#words'), '结局一　魂离');
  const endingActs = await page.locator('#ui .black .actions button').evaluateAll(nodes => nodes.map(node => node.dataset.act));
  assert.deepEqual(endingActs, ['replay', 'retry', 'home']);
  assert.equal(await page.locator('#ui .black [data-act="retry"]').textContent(), '退回安全位置');

  await act(page, 'retry');
  live = await state(page);
  assert.equal(live.ending, null);
  assert.equal(live.distance, 4);
  assert.equal(live.lightMs, 0);
  assert.equal(live.chapter, 2);
  assert.equal(await page.locator('#world').isHidden(), false, 'retry brings the world back');
  assert.equal(await page.evaluate(() => document.body.classList.contains('lit')), false);
  assert.equal(await text(page, '#ui #light'), '余光已灭');
  assert.equal(await page.locator('#ui .journal').count(), 1);
  const retried = await saved(page, AUTO_KEY);
  assert.equal(retried.ending, null);
  assert.equal(retried.distance, 4);
  assert.deepEqual(errors, []);
});

test('18 completion supports staying, escaping to the stairs and the trapped ending', async t => {
  const { page, errors } = await seededPage(t, almostComplete);

  let live = await state(page);
  assert.equal(live.chapter, 2);
  assert.equal(live.area, 2);
  assert.equal(live.memories.length, 10);
  assert.equal(await page.evaluate(() => Story.complete(s)), false);
  assert.equal(await text(page, '#ui .journal .bar span'), '10 / 11');
  assert.equal(await text(page, '#ui .hero .left .kicker'), '地下室　/　03');
  assert.equal(await page.locator('#ui .journal [data-act="escape"]').isDisabled(), true);
  let list = await rows(page);
  assert.deepEqual(list.map(row => row.name), ['储藏室门被锁住', '没有拨完的求救电话', '空转的录音机']);
  assert.deepEqual(list.map(row => row.tag), ['已收录', '已收录', '0 / 2']);
  assert.ok((await text(page, '#ui .journal .hint')).startsWith('先处理可操作的异常'));

  await act(page, 'task:confession_tape');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '空转的录音机');
  assert.equal(await text(page, '#ui .scrim .panel .eyebrow'), '步骤 01 / 02');
  assert.ok((await text(page, '#ui .scrim .panel .paper')).includes('打开储藏室铁盒'));
  await act(page, 'solve:confession_tape');
  assert.equal(await text(page, '#ui .scrim .panel .eyebrow'), '步骤 02 / 02');
  assert.ok((await text(page, '#ui .scrim .panel .paper')).includes('放入磁带，按下播放键'));
  await act(page, 'solve:confession_tape');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '磁带里的自白');
  assert.equal(await page.locator('#ui .scrim [data-act="play:sound_confession_tape"]').count(), 1);
  live = await state(page);
  assert.equal(live.steps.confession_tape, 2);
  assert.equal(live.memories.length, 11);
  assert.equal(live.memories.at(-1), 'sound_confession_tape');
  assert.equal(await page.evaluate(() => Story.complete(s)), true);
  await act(page, 'close');

  assert.equal(await text(page, '#ui .journal .bar span'), '11 / 11');
  assert.equal(await text(page, '#ui .journal .hint'), '十一段记忆都在这里了。返回出口。');
  assert.equal(await page.locator('#ui .journal [data-act="escape"]').isDisabled(), false);
  assert.ok((await rows(page)).every(row => row.tag === '已收录' && row.received));

  await act(page, 'escape');
  live = await state(page);
  assert.equal(live.chapter, 3);
  assert.equal(live.area, 0);
  assert.equal(live.distance, 4);
  assert.equal(live.lightMs, 0);
  assert.equal(live.reward, 0);
  assert.equal(await text(page, '#ui header .kicker'), '第三章　/　重生');
  assert.equal(await text(page, '#ui .narrative h2'), '游戏测试完成');
  assert.equal(await page.locator('#ui [data-act="stay"]').count(), 0, 'no staying before the reward');

  await act(page, 'reward');
  live = await state(page);
  assert.equal(live.reward, 1);
  assert.equal(await text(page, '#ui .narrative h2'), '没有收到奖励');
  await act(page, 'stay');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '真的留下吗？');
  await act(page, 'accept');
  assert.equal((await state(page)).ending, 'stayed');
  await page.waitForSelector('#ui .black');
  await reachEndingButtons(page);
  assert.equal(await text(page, '#words'), '结局三　虚假重生');
  assert.equal(await page.locator('#ui .black [data-act="retry"]').textContent(), '回到选择前');

  await act(page, 'retry');
  live = await state(page);
  assert.equal(live.ending, null);
  assert.equal(live.chapter, 3);
  assert.equal(live.reward, 1);
  assert.equal(live.returns, 0);
  assert.equal(live.boards, 0);
  assert.equal(await text(page, '#ui .narrative h2'), '没有收到奖励');
  assert.equal((await saved(page, AUTO_KEY)).chapter, 3, 'retry re-enables autosaving');

  await act(page, 'exit');
  live = await state(page);
  assert.equal(live.returns, 1);
  assert.equal(live.chapter, 3);
  assert.equal(await text(page, '#ui .narrative h2'), '门后，还是那间屋子');
  assert.equal(await page.locator('#ui [data-act="exit"]').textContent(), '循着光去楼梯');
  await act(page, 'exit');
  live = await state(page);
  assert.equal(live.returns, 2);
  assert.equal(live.chapter, 4);
  assert.equal(live.area, 0);
  assert.equal(live.boards, 0);
  assert.equal(await text(page, '#ui .narrative h2'), '通往天堂的楼梯');

  await act(page, 'break');
  await act(page, 'break');
  await act(page, 'break');
  await page.waitForFunction(() => document.querySelector('#ui .black') || document.querySelector('#ui [data-act="wall"]'));
  if (await page.locator('#ui [data-act="wall"]').count()) await act(page, 'wall');
  await page.waitForSelector('#ui .black');
  live = await state(page);
  assert.equal(live.chapter, 4);
  assert.equal(live.boards, 3);
  assert.equal(live.ending, 'trapped');
  await reachEndingButtons(page);
  assert.equal(await text(page, '#words'), '结局二　永恒囚禁');

  await act(page, 'home');
  assert.equal(await state(page), null);
  assert.equal(await text(page, '#ui .menu h1'), '旧宅');
  assert.equal(await page.locator('#ui [data-act="continue"]').isDisabled(), false);
  const footer = await text(page, '#ui footer');
  assert.ok(footer.includes('自动存档') && footer.includes('第四章 · 天堂？地狱？'), footer);
  assert.equal(await page.locator('#ui .scrim').count(), 0);
  assert.deepEqual(errors, []);
});

test('19 help sheet lists the controls and returns to the sheet it was opened from', async t => {
  const { page, errors } = await openPage(t);
  await act(page, 'help');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '操作说明');
  let help = await text(page, '#ui .scrim .panel');
  assert.ok(help.includes('点击地点切换房间，再点物品查看和收录'));
  assert.ok(help.includes('按 K 拍照，照亮周围 30 秒'));
  assert.ok(help.includes('按 B 查阅物品夹，按 Esc 或 P 暂停'));
  assert.ok(help.includes('进度会在本机自动保存，暂停时可另存 JSON'));
  await act(page, 'close');
  assert.equal(await page.locator('#ui .scrim').count(), 0);
  assert.equal(await text(page, '#ui .menu h1'), '旧宅');

  await act(page, 'new');
  await act(page, 'start');
  await page.keyboard.press('Escape');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '暂停');
  await act(page, 'help');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '操作说明');
  help = await text(page, '#ui .scrim .panel');
  assert.ok(help.includes('点击地点切换房间'));
  await act(page, 'close');
  assert.equal(await text(page, '#ui .scrim .panel h2'), '暂停', 'help opened from pause returns to pause');
  await page.keyboard.press('Escape');
  assert.equal(await page.locator('#ui .scrim').count(), 0);
  assert.equal(await text(page, '#ui .journal h3'), '成长资料');
  assert.deepEqual(errors, []);
});

test('20 narrow viewport switches to the compact responsive layout', async t => {
  const { page, errors } = await openPage(t, { viewport: VIEWPORT });
  const menuFontWide = parseFloat(await page.locator('#ui .menu h1').evaluate(node => getComputedStyle(node).fontSize));
  assert.ok(menuFontWide > 110, 'desktop menu title uses the large clamp size, got ' + menuFontWide);

  await act(page, 'new');
  await act(page, 'start');
  const hero = page.locator('#ui .hero');
  assert.equal(await hero.evaluate(node => getComputedStyle(node).flexDirection), 'row');
  const wideJournal = await page.locator('#ui .journal').boundingBox();
  assert.ok(wideJournal.width < 480, 'desktop journal is a fixed 410px panel, got ' + wideJournal.width);
  assert.notEqual(await page.locator('#ui kbd').first().evaluate(node => getComputedStyle(node).display), 'none', 'keyboard hints are visible on desktop');

  await page.setViewportSize({ width: 390, height: 780 });
  assert.equal(await hero.evaluate(node => getComputedStyle(node).flexDirection), 'column');
  const heroBox = await hero.boundingBox();
  const journalBox = await page.locator('#ui .journal').boundingBox();
  assert.ok(Math.abs(heroBox.width - journalBox.width) < 2, `journal ${journalBox.width} should fill the ${heroBox.width}px hero on a narrow screen`);
  assert.ok(journalBox.x >= 0 && journalBox.x + journalBox.width <= 391, 'journal stays inside the viewport');
  assert.equal(await page.locator('#ui kbd').first().evaluate(node => getComputedStyle(node).display), 'none', 'keyboard hints are hidden on a narrow screen');

  await page.reload();
  assert.equal(await text(page, '#ui .menu h1'), '旧宅');
  assert.equal(await page.locator('#ui .menu h1').evaluate(node => getComputedStyle(node).fontSize), '96px');
  assert.deepEqual(errors, []);
});
