'use strict';
const { test } = require('node:test');
const assert = require('node:assert');
const { evaluatePr, hasStarred, isExempt, MARKER } = require('./star-gate.js');

// stargazers / starred: array of logins / full_names, or { error: status }.
function mockGithub({ stargazers = [], starred = [], comments = [] } = {}) {
  const calls = { created: [], updated: [], routes: [] };
  const respond = (source, map) => {
    if (source && !Array.isArray(source) && source.error) {
      const err = new Error(`HTTP ${source.error}`); err.status = source.error;
      throw err;
    }
    return { data: source.map(map) };
  };
  const github = {
    calls,
    async request(route) {
      calls.routes.push(route);
      if (route === 'GET /repos/{owner}/{repo}/stargazers') {
        return respond(stargazers, (login) => ({ login }));
      }
      if (route === 'GET /users/{username}/starred') {
        return respond(starred, (full_name) => ({ full_name }));
      }
      throw new Error(`unexpected route ${route}`);
    },
    async paginate(fn, params) { return fn(params); },
    rest: {
      issues: {
        async listComments() { return comments; },
        async createComment(args) { calls.created.push(args); },
        async updateComment(args) { calls.updated.push(args); },
      },
    },
  };
  return github;
}

const pr = (login, type = 'User', author_association = 'NONE') => ({
  number: 1, user: { login, type }, author_association,
});
const gateComment = (id, body) => ({
  id, user: { login: 'github-actions[bot]', type: 'Bot' }, body,
});

test('owner, collaborators and bots are exempt', () => {
  assert.equal(isExempt({ login: 'Zul-Qarnain', type: 'User' }, 'Zul-Qarnain'), true);
  assert.equal(isExempt({ login: 'dependabot[bot]', type: 'Bot' }, 'Zul-Qarnain'), true);
  assert.equal(isExempt({ login: 'alice', type: 'User' }, 'Zul-Qarnain', 'COLLABORATOR'), true);
  assert.equal(isExempt({ login: 'alice', type: 'User' }, 'Zul-Qarnain', 'MEMBER'), true);
  assert.equal(isExempt({ login: 'alice', type: 'User' }, 'Zul-Qarnain', 'NONE'), false);
});

test('stargazer passes via stargazers list', async () => {
  const gh = mockGithub({ stargazers: ['alice'] });
  assert.equal(await hasStarred(gh, 'alice', 'Zul-Qarnain', 'okhor-app'), true);
});

test('stargazers 403 falls back to author public starred list', async () => {
  const gh = mockGithub({
    stargazers: { error: 403 },
    starred: ['someone/other', 'Zul-Qarnain/okhor-app'],
  });
  assert.equal(await hasStarred(gh, 'alice', 'Zul-Qarnain', 'okhor-app'), true);
});

test('stargazers 404 falls back too (the old broken endpoint shape)', async () => {
  const gh = mockGithub({
    stargazers: { error: 404 },
    starred: ['zul-qarnain/Blood-Okhor'], // case-insensitive
  });
  assert.equal(await hasStarred(gh, 'alice', 'Zul-Qarnain', 'okhor-app'), true);
});

test('definitive miss on fallback is not starred even if stargazers errored', async () => {
  const gh = mockGithub({ stargazers: { error: 403 }, starred: [] });
  assert.equal(await hasStarred(gh, 'alice', 'Zul-Qarnain', 'okhor-app'), false);
});

test('definitive miss on stargazers is not starred even if fallback errored', async () => {
  const gh = mockGithub({ stargazers: ['bob'], starred: { error: 500 } });
  assert.equal(await hasStarred(gh, 'alice', 'Zul-Qarnain', 'okhor-app'), false);
});

test('both sources unverifiable throws (fail closed)', async () => {
  const gh = mockGithub({ stargazers: { error: 403 }, starred: { error: 401 } });
  await assert.rejects(
    hasStarred(gh, 'alice', 'Zul-Qarnain', 'okhor-app'),
    /both star sources unverifiable/,
  );
});

test('non-stargazer fails and gets one polite comment', async () => {
  const gh = mockGithub({ stargazers: { error: 403 }, starred: [] });
  const r = await evaluatePr(gh, 'Zul-Qarnain', 'okhor-app', pr('alice'));
  assert.deepEqual(r, { exempt: false, starred: false, ok: false, unverifiable: false });
  assert.equal(gh.calls.created.length, 1);
  assert.ok(gh.calls.created[0].body.includes(MARKER));
  assert.ok(gh.calls.created[0].body.includes(
    'If this project helps you, a star ⭐ means a lot and helps others '
    + 'find it — please star',
  ));
});

test('existing gate comment is updated, not duplicated', async () => {
  const gh = mockGithub({
    starred: [],
    comments: [gateComment(9, `${MARKER}\nold text`)],
  });
  await evaluatePr(gh, 'Zul-Qarnain', 'okhor-app', pr('alice'));
  assert.equal(gh.calls.created.length, 0);
  assert.equal(gh.calls.updated.length, 1);
  assert.equal(gh.calls.updated[0].comment_id, 9);
});

test('marker comment from a non-gate author is never edited', async () => {
  const gh = mockGithub({
    starred: [],
    comments: [{ id: 5, user: { login: 'alice', type: 'User' }, body: `${MARKER}\nfake` }],
  });
  await evaluatePr(gh, 'Zul-Qarnain', 'okhor-app', pr('alice'));
  assert.equal(gh.calls.updated.length, 0);
  assert.equal(gh.calls.created.length, 1);
});

test('stargazer via fallback passes with no new comment', async () => {
  const gh = mockGithub({
    stargazers: { error: 403 },
    starred: ['Zul-Qarnain/okhor-app'],
  });
  const r = await evaluatePr(gh, 'Zul-Qarnain', 'okhor-app', pr('bob'));
  assert.equal(r.ok, true);
  assert.equal(gh.calls.created.length, 0);
});

test('stargazer with old gate comment gets it flipped to green', async () => {
  const gh = mockGithub({
    starred: ['Zul-Qarnain/okhor-app'],
    comments: [gateComment(7, `${MARKER}\nplease star`)],
  });
  const r = await evaluatePr(gh, 'Zul-Qarnain', 'okhor-app', pr('bob'));
  assert.equal(r.ok, true);
  assert.equal(gh.calls.updated.length, 1);
  assert.ok(gh.calls.updated[0].body.includes('now green'));
});

test('unverifiable author fails closed with could-not-verify comment', async () => {
  const gh = mockGithub({ stargazers: { error: 403 }, starred: { error: 503 } });
  const r = await evaluatePr(gh, 'Zul-Qarnain', 'okhor-app', pr('alice'));
  assert.deepEqual(r, { exempt: false, starred: false, ok: false, unverifiable: true });
  assert.equal(gh.calls.created.length, 1);
  assert.ok(gh.calls.created[0].body.includes('could not verify'));
});

test('exempt author passes without star lookup or comment', async () => {
  const gh = mockGithub({ stargazers: { error: 403 }, starred: [] });
  const r = await evaluatePr(gh, 'Zul-Qarnain', 'okhor-app', pr('Zul-Qarnain'));
  assert.equal(r.ok, true);
  assert.equal(gh.calls.routes.length, 0);
  assert.equal(gh.calls.created.length, 0);
});

test('collaborator passes without star lookup', async () => {
  const gh = mockGithub({ starred: [] });
  const r = await evaluatePr(
    gh, 'Zul-Qarnain', 'okhor-app', pr('alice', 'User', 'COLLABORATOR'),
  );
  assert.equal(r.ok, true);
  assert.equal(gh.calls.routes.length, 0);
});
