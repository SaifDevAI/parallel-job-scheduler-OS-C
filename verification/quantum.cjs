const assert = require('node:assert/strict');

async function schedule(options) {
  return fetch('http://127.0.0.1:3000/api/demos/schedule', {
    method: 'POST',
    headers: { 'content-type': 'application/json' },
    body: JSON.stringify({ jobs: [{ burst: 5 }], algorithm: 'RR', ...options }),
  });
}

async function main() {
  for (const quantum of [0, -1, 1.5, 100001, null, false, '', '2']) {
    const response = await schedule({ quantum });
    assert.equal(response.status, 400, JSON.stringify({ quantum }));
    assert.ok((await response.json()).error);
  }
  for (const [options, firstTurn, turns] of [[{}, 2, 3], [{ quantum: 1 }, 1, 5], [{ quantum: 3 }, 3, 2]]) {
    const response = await schedule(options);
    assert.equal(response.status, 200);
    const result = await response.json();
    assert.equal(result.firstTurn, firstTurn);
    assert.equal(result.order.length, turns);
  }
  console.log('PASS quantum validation, omitted default and explicit valid values');
}

main().catch(error => { console.error(error); process.exitCode = 1; });
