/* Included in regress.c after its environment and keyboard helpers. */
#ifndef OSO_H
#define OSO_H
#ifdef RAYMAN2_REGRESS
void oso_world(double x, double y, double z);

#ifdef OSO_IMPLEMENTATION
static FILE *oso_open(const char *suffix, const char *mode)
{
    char path[4096];
    if (!fn_bEnv("OSO_DIR", path, sizeof(path)) ||
        strlen(path) + strlen(suffix) >= sizeof(path))
        return NULL;
    strcat(path, suffix);
    return fopen(path, mode);
}

/* Only seat 1 owns the existing keyboard. Seat 2 has no actor binding. */
static void oso_keyboard(unsigned char *keys)
{
    static const char *names[] = {"UP", "DOWN", "LEFT", "RIGHT"};
    static unsigned long last, changed;
    static int seen;
    unsigned long seq, mask;
    unsigned char code;
    int i, valid;
    char extra;
    FILE *input = oso_open("/input1.txt", "rb");
    if (!input) return;
    valid = fscanf(input, "%lu %lu %c", &seq, &mask, &extra);
    fclose(input);
    if (valid != 2 || mask > 15) return;
    if (!seen || seq != last) {
        seen = 1;
        last = seq;
        changed = gs_ulFrame;
    }
    if (gs_ulFrame - changed >= 15) return;
    for (i = 0; i < 4; ++i)
        if ((mask & (1ul << i)) && fn_iParseKey(names[i], &code))
            keys[code] = INO_C_ucKeyDown;
}

void oso_world(double x, double y, double z)
{
    static unsigned long tick;
    static FILE *out;
    if (!REGRESS_fn_bActive()) return;
    if (!out) out = oso_open("/world.txt", "ab");
    if (!out) return;
    fprintf(out, "STATE %lu %.9g %.9g %.9g\n", ++tick, x, y, z);
    fflush(out);
}
#endif
#endif
#endif
