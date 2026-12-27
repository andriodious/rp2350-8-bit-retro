// Run with node tests/a3000/elite_actions.cjs [generated a3000.html].
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const page = fs.readFileSync(process.argv[2] || 'src/common/api/web/index.html', 'utf8');
const renderer = page.slice(page.indexOf('const eliteActionHelp'), page.indexOf('async function pollProgram()'));
const children = [], requests = [];
const row = {children, appendChild(b) { children.push(b); }, get lastElementChild() { return children.at(-1); }};
const context = {
    builtFor: 'a3000', $: id => { assert.equal(id, 'pactions'); return row; },
    document: {createElement: () => ({
        dataset: {}, classList: {add() {}},
        replaceWith(b) { children[children.indexOf(this)] = b; },
        remove() { children.splice(children.indexOf(this), 1); }
    })},
    async api(path, cmd) { requests.push([path, cmd]); return {}; },
    pollProgram() {}
};
const render = vm.runInNewContext(renderer + '\nrenderProgramActions', context);

async function check() {
    for (const volume of [true, false]) {
        for (const [cmd, label, help] of [
            ['show', 'Enable flourishes', /rear.*victory rolls/i],
            ['plain', 'Disable flourishes', /defensive/i]
        ]) {
            const actions = [{label, cmd}, {label: 'Stop', cmd: 'stop'}, {label: 'Start', cmd: 'start'}];
            if (volume) actions.push({label: 'Cycle music volume', cmd: 'level'});
            actions.push({label: 'Enable auto turbo', cmd: 'boost'});
            const panel = {title: 'Elite Agent', actions};
            render(panel);
            assert.equal(children.length, actions.length);
            assert.equal(children[0].textContent, 'Start');
            const toggle = children.at(-1);
            assert.equal(toggle.textContent, label);
            assert.match(toggle.title, help);
            render(panel);
            assert.equal(children.at(-1), toggle, 'unchanged polls should preserve hover help');
            await toggle.onclick();
            assert.deepEqual(requests.at(-1), ['/api/command', cmd]);
        }
    }
    const actions = [{label: 'Show', cmd: 'show'}, {label: 'Start', cmd: 'start'}];
    for (const [machine, title] of [['a3000', 'Other'], ['master', 'Elite Agent']]) {
        context.builtFor = machine;
        render({title, actions});
        assert.equal(children[0].textContent, 'Show');
        assert.equal(children[0].title, undefined);
    }
    console.log('Elite flourishes order, hover help, commands and panel isolation passed');
}
check().catch(error => { console.error(error); process.exitCode = 1; });
