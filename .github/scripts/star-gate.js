'use strict';

// Star gate: contributors must star the repository before their PR can merge.
// Runs from the base branch under pull_request_target. It never checks out or
// executes PR code; it only reads PR metadata and the star state.
//
// Star visibility: the check uses the workflow GITHUB_TOKEN only; no
// personal token is stored. It looks for the author in the repository's
// stargazers, then falls back to the author's public starred list. The
// fallback matters: the stargazers endpoint is restricted to repository
// admins/collaborators, so the workflow token routinely gets 403/404 there
// (this is what broke this gate for external PRs before the fallback --
// the old single-user starred endpoint answered 404 for everyone), while
// the author's public starred list stays readable. A private star is
// invisible to both, so it cannot pass the gate; the PR comment and
// CONTRIBUTING.md say so.
//
// API errors: an error (403/401/404/5xx, rate limit, network) or a list
// longer than the pagination cap makes that one source unverifiable, and
// the other source is still consulted. The gate fails closed only when
// both sources are unverifiable. If either source is read to the end
// without a match, that is a definitive "not starred (publicly)". The
// scheduled refresh recovers automatically once the API is back.

const MARKER = '<!-- star-gate -->';
// Only ever edit our own gate comment; anyone can paste the marker into a
// comment of theirs, and PATCHing that would 403 and wedge the gate.
const GATE_COMMENT_AUTHOR = 'github-actions[bot]';
const EXEMPT_LOGINS = new Set(['dependabot[bot]', 'github-actions[bot]', 'renovate[bot]']);
const EXEMPT_ASSOCIATIONS = new Set(['OWNER', 'MEMBER', 'COLLABORATOR']);
const MAX_PAGES = 20; // 20 * 100 = 2000 entries per list, then fall back / stop.
const PAGE_SIZE = 100;

function isExempt(author, repoOwner, authorAssociation) {
  if (!author || !author.login) return true;
  if (author.login.toLowerCase() === repoOwner.toLowerCase()) return true;
  if (author.type === 'Bot') return true;
  if (author.login.endsWith('[bot]')) return true;
  if (EXEMPT_LOGINS.has(author.login)) return true;
  return EXEMPT_ASSOCIATIONS.has((authorAssociation || '').toUpperCase());
}

function failComment(author, owner, repo) {
  return [
    MARKER,
    `Hi @${author}, thank you so much for this pull request! 🙏`,
    '',
    'If this project helps you, a star ⭐ means a lot and helps ' +
      `others find it — please star https://github.com/${owner}/${repo} ` +
      'before merging, thank you!',
    '',
    'After starring, the `star-gate` check turns green automatically ' +
      'within 15 minutes, or immediately if you push a new commit or ' +
      'reopen the PR. Please star **publicly**: a private star is not ' +
      'visible to the check, so it would keep this PR blocked. ' +
      'See CONTRIBUTING.md for details.',
  ].join('\n');
}

function errorComment(author, owner, repo) {
  return [
    MARKER,
    `Hi @${author}, thank you so much for this pull request! 🙏`,
    '',
    '⭐ **Star gate: could not verify yet.** GitHub\'s API did not give ' +
      'a definitive answer, so this PR stays blocked for now (the gate ' +
      'fails closed). It re-checks automatically every 15 minutes; no ' +
      'action is needed unless you have not starred ' +
      `https://github.com/${owner}/${repo} yet — in that case, if this ` +
      'project helps you, a star ⭐ means a lot and helps others find ' +
      'it — please star before merging, thank you! Please star ' +
      '**publicly**: a private star is not visible to the check.',
  ].join('\n');
}

function passComment(author) {
  return [
    MARKER,
    `Thanks for starring, @${author}! ⭐ The star gate is now green.`,
  ].join('\n');
}

// Scan one paginated list source. fetchPage(page) resolves to an array.
// Returns { found, done, error }: done means the list was read to the end,
// so "not found" is definitive; an error or the pagination cap makes the
// source unverifiable instead.
async function scanSource(fetchPage, matches) {
  let count = 0;
  try {
    for (let page = 1; page <= MAX_PAGES; page += 1) {
      const items = await fetchPage(page);
      if (!Array.isArray(items)) {
        throw new Error('unexpected non-list response');
      }
      for (const item of items) {
        count += 1;
        if (item && matches(item)) return { found: true, done: false, error: null };
      }
      if (items.length < PAGE_SIZE) return { found: false, done: true, error: null };
    }
  } catch (err) {
    return { found: false, done: false, error: err };
  }
  return { found: false, done: count < MAX_PAGES * PAGE_SIZE, error: null };
}

// True only on a definitive public star; false on a definitive miss.
// Throws only when both sources are unverifiable.
async function hasStarred(github, username, owner, repo) {
  const author = username.toLowerCase();
  const fullName = `${owner}/${repo}`.toLowerCase();

  // 1. The repository's stargazers.
  const stargazers = await scanSource(
    async (page) => (await github.request(
      'GET /repos/{owner}/{repo}/stargazers',
      { owner, repo, per_page: PAGE_SIZE, page },
    )).data,
    (user) => (user.login || '').toLowerCase() === author,
  );
  if (stargazers.found) return true;

  // 2. Fallback: the author's public starred list. Covers the stargazers
  //    endpoint refusing the workflow token, and either list being longer
  //    than the pagination cap.
  const starred = await scanSource(
    async (page) => (await github.request(
      'GET /users/{username}/starred',
      { username, per_page: PAGE_SIZE, page },
    )).data,
    (entry) => (entry.full_name || '').toLowerCase() === fullName,
  );
  if (starred.found) return true;

  // Either list read to the end without a match proves there is no
  // public star, whatever happened to the other source.
  if (stargazers.done || starred.done) return false;

  const describe = (label, source) => (source.error
    ? `${label}: ${source.error.message || source.error}`
    : `${label}: longer than ${MAX_PAGES * PAGE_SIZE} entries (pagination cap)`);
  throw new Error(
    'both star sources unverifiable ('
    + `${describe('stargazers', stargazers)}; `
    + `${describe("author's starred list", starred)})`,
  );
}

async function findGateComment(github, owner, repo, prNumber) {
  const comments = await github.paginate(
    github.rest.issues.listComments,
    { owner, repo, issue_number: prNumber, per_page: 100 },
  );
  return comments.find(
    (c) => c.user && c.user.login === GATE_COMMENT_AUTHOR
      && c.body && c.body.includes(MARKER),
  );
}

async function upsertComment(github, owner, repo, prNumber, body) {
  const existing = await findGateComment(github, owner, repo, prNumber);
  if (existing) {
    if (existing.body !== body) {
      await github.rest.issues.updateComment({
        owner, repo, comment_id: existing.id, body,
      });
    }
    return 'updated';
  }
  await github.rest.issues.createComment({
    owner, repo, issue_number: prNumber, body,
  });
  return 'created';
}

// Evaluate one PR. Returns { exempt, starred, ok, unverifiable }.
async function evaluatePr(github, owner, repo, pr, { comment = true } = {}) {
  const author = pr.user;
  if (isExempt(author, owner, pr.author_association)) {
    return { exempt: true, starred: true, ok: true, unverifiable: false };
  }
  let starred;
  try {
    starred = await hasStarred(github, author.login, owner, repo);
  } catch (err) {
    // Fail closed: an unverifiable author does not pass.
    if (comment) {
      await upsertComment(github, owner, repo, pr.number,
        errorComment(author.login, owner, repo));
    }
    return { exempt: false, starred: false, ok: false, unverifiable: true };
  }
  if (comment) {
    if (!starred) {
      await upsertComment(github, owner, repo, pr.number,
        failComment(author.login, owner, repo));
    } else {
      // Only update an existing gate comment; don't add noise to clean PRs.
      const existing = await findGateComment(github, owner, repo, pr.number);
      if (existing && !existing.body.includes('now green')) {
        await github.rest.issues.updateComment({
          owner, repo, comment_id: existing.id, body: passComment(author.login),
        });
      }
    }
  }
  return { exempt: false, starred, ok: starred, unverifiable: false };
}

async function main({ github, context, core }) {
  const { owner, repo } = context.repo;

  if (context.eventName === 'schedule' || context.eventName === 'workflow_dispatch') {
    // Refresh the gate on every open PR: create a fresh check run on each
    // PR head SHA so contributors who starred after opening go green
    // without pushing a new commit.
    const prs = await github.paginate(github.rest.pulls.list, {
      owner, repo, state: 'open', per_page: 100,
    });
    for (const pr of prs) {
      const result = await evaluatePr(github, owner, repo, pr);
      await github.rest.checks.create({
        owner, repo,
        name: 'star-gate',
        head_sha: pr.head.sha,
        status: 'completed',
        conclusion: result.ok ? 'success' : 'failure',
        output: {
          title: result.ok ? 'Star gate passed' : 'Star required',
          summary: result.exempt
            ? 'Author is exempt (owner, collaborator or bot).'
            : result.unverifiable
              ? `Could not verify whether @${pr.user.login} has starred `
                + `${owner}/${repo} yet; will re-check on the next refresh.`
              : result.starred
                ? `@${pr.user.login} has starred ${owner}/${repo}. Thank you!`
                : `@${pr.user.login} has not starred ${owner}/${repo} yet. `
                  + 'If this project helps you, a star ⭐ means a lot and '
                  + 'helps others find it — please star before merging, '
                  + 'thank you!',
        },
      });
      core.info(`PR #${pr.number} @${pr.user.login}: ok=${result.ok}`);
    }
    return;
  }

  const pr = context.payload.pull_request;
  const result = await evaluatePr(github, owner, repo, pr);
  if (result.ok) {
    core.info(result.exempt
      ? `Author @${pr.user.login} is exempt from the star gate.`
      : `@${pr.user.login} has starred ${owner}/${repo}. Star gate passed.`);
    return;
  }
  core.setFailed(result.unverifiable
    ? `Star gate: could not verify whether @${pr.user.login} has starred `
      + `${owner}/${repo} yet; failing closed, will re-check automatically.`
    : `Star required: @${pr.user.login} has not starred ${owner}/${repo} yet. `
      + 'If this project helps you, a star ⭐ means a lot and helps others '
      + `find it — please star https://github.com/${owner}/${repo} before `
      + 'merging, thank you! See CONTRIBUTING.md.');
}

module.exports = {
  main, evaluatePr, hasStarred, isExempt,
  failComment, errorComment, passComment, MARKER,
};
