// Input: one normalized, complete record per host step with aligned client views.
// Validate both required cutscene scenarios and the return to gameplay.
function checkPresentation(rows) {
    let epoch = -1, tick = 0, prior = null, played = 0, complete = 0;
    for (const r of rows) {
        const check = (v, message) => {
            if (!v) throw new Error("tick " + r.tick + " " + message);
        };
        check(Number.isSafeInteger(r.revision) && r.revision > 0 &&
              r.revision >= epoch, "revision");
        if (epoch !== r.revision) {
            epoch = r.revision;
            prior = null;
            tick = 0;
        }
        check(Number.isSafeInteger(r.tick) && r.tick > tick, "tick order");
        check([r.occupied, r.dead, r.visible].every(x =>
            Number.isInteger(x) && x >= 0 && x <= 15), "mask");
        check(r.occupied && !(r.dead & ~r.occupied) &&
              !(r.visible & ~r.occupied), "seat outside roster");
        check(Number.isSafeInteger(r.scene) && r.scene >= 0 &&
              Number.isInteger(r.remaining) && r.remaining >= 0 &&
              r.remaining <= 600, "clock or scene");
        check(r.dead !== r.occupied, "wipe belongs in recovery test");
        const bit = r.dead ? 2 : 1;
        if (r.scene && prior && prior.scene === r.scene) {
            check(prior.dead === r.dead, "life changed during scene");
            check(prior.remaining === r.remaining, "respawn clock moved");
        }
        if (prior && prior.scene && !r.scene)
            complete |= prior.dead ? 2 : 1;
        let seen = 0;
        for (const v of r.views) {
            check(Number.isInteger(v.seat) && v.seat >= 1 && v.seat <= 4, "seat");
            const self = 1 << (v.seat - 1);
            check((r.occupied & self) && !(seen & self), "unexpected client");
            seen |= self;
            check(v.scene === r.scene && v.tick === r.tick &&
                  v.revision === epoch, "misaligned view");
            const extras = r.scene ? 0 : r.visible & ~self;
            check(v.extraMask === extras, "wrong visible co-op cast");
            check(v.labelMask === (v.labelsEnabled ? extras : 0), "nameplate");
            check(v.barMask === v.labelMask, "health bar");
            if (r.scene) {
                check(v.input === 0 && v.banner === false, "input or overlay");
                check(v.nativeCast === r.nativeCast &&
                      typeof r.nativeCast === "string", "native cast");
            }
        }
        check(seen === r.occupied, "missing client");
        if (r.scene && (seen & (seen - 1))) played |= bit;
        prior = r;
        tick = r.tick;
    }
    if (played !== 3 || complete !== 3 || prior.scene)
        throw new Error("need both alive and one dead with gameplay following each");
    return true;
}
if (typeof module !== "undefined") module.exports = checkPresentation;
