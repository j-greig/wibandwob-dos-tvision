/** node --test app/llm/sdk_bridge/lately_test.js : no model, no network. */
const { test } = require('node:test');
const assert = require('node:assert/strict');
const { answer } = require('./lately');

const page = '# x\n\n## Wants\n\n- WANT\n\n## Lately\n\n- 2026-12-27, a film on X: the teapot sang in Dundee\n\n## Now\n\n- doing: tea\n';
const get = async () => ({ ok: true, status: 200, text: async () => page });

test('a fact that is only in Lately reaches a model that holds no tools', async () => {
    let asked;
    const query = q => { asked = q; return (async function* () { yield { type: 'result', subtype: 'success', result: 'We made a film:\n the teapot sang. ' + 'x'.repeat(2000) }; })(); };
    const said = await answer('what did you make yesterday?', query, 'm', get);
    const { value } = await asked.prompt.next();
    const prompt = value.message.content;
    assert.match(prompt, /teapot sang in Dundee/);
    assert.doesNotMatch(prompt, /WANT/);
    assert.deepEqual([asked.options.tools, asked.options.allowedTools, asked.options.mcpServers, asked.options.maxTurns], [[], [], {}, 1]);
    assert.equal((await asked.options.canUseTool('mcp__tui-control__tui_menu_command')).behavior, 'deny');
    assert.ok(said.startsWith('We made a film: the teapot sang.') && said.length <= 700);
});

test('a page that cannot be read is an error, never a guess', async () => {
    await assert.rejects(answer('?', () => assert.fail('no call'), 'm', async () => ({ ok: false, status: 500 })), /500/);
});
