const check = require("./presentation.js");
const assert = require("node:assert/strict");
let positive = 0, negative = 0;
for (const enabled of [true,false]) for (let occupied=1; occupied<=15; occupied++) {
    if (!(occupied & (occupied-1))) continue;
    for (let dead=1; dead<=15; dead++) {
        if (dead===occupied || dead & ~occupied) continue;
        const rows = [0,1,1,0,0,2,2,0].map((scene, i) => {
            const tick = i+1, d = i>=4 ? dead : 0, visible = occupied & ~d;
            const views = [1,2,3,4].filter(x => occupied & (1<<(x-1))).map(seat => {
                const mask = scene ? 0 : visible & ~(1<<(seat-1));
                return {seat, scene, tick, revision:1, extraMask:mask, labelMask:enabled?mask:0,
                        barMask:enabled?mask:0, labelsEnabled:enabled, nativeCast:"script", input:0, banner:false};
            });
            return {scene, tick, occupied, dead:d, visible, remaining:d?420:0,
                    revision:1, nativeCast:"script", views};
        });
        assert(check(rows));
        positive++;
        for (const corrupt of [
            a => a[5].views[0].extraMask=1,
            a => a[5].views[0].labelMask=1,
            a => a[2].views.pop(),
            a => a[6].remaining--,
            a => a[2].views[0].input=1,
            a => a[3].views[0].barMask=31
        ]) {
            const copy = JSON.parse(JSON.stringify(rows));
            corrupt(copy);
            assert.throws(() => check(copy));
            negative++;
        }
    }
}
assert.equal(positive,100);
assert.equal(negative,600);
