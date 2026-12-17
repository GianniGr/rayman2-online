#ifndef OSO_UI_H
#define OSO_UI_H
#include <stdint.h>

/* Slots are indexed by seat - 1. Bit zero is seat 1. */
enum OsoUiPhase { OSO_UI_LOBBY, OSO_UI_PLAY, OSO_UI_SCENE, OSO_UI_WIPE };
enum OsoUiButton {
    OSO_UI_START = 1, OSO_UI_A = 2, OSO_UI_B = 4,
    OSO_UI_LB = 8, OSO_UI_RB = 16, OSO_UI_BACK = 32
};
enum OsoUiAction {
    OSO_UI_PAUSE = 1, OSO_UI_RESUME = 2, OSO_UI_READY = 4,
    OSO_UI_UNREADY = 8, OSO_UI_SKIP = 16, OSO_UI_ROSTER = 32
};
typedef struct {
    uint64_t generation;
    char name[25]; /* local display encoding, printable ASCII */
    unsigned hp, max_hp;
} OsoUiPlayer;

typedef struct {
    uint64_t session, revision, tick, serial; /* serial advances even while paused */
    unsigned connected, loaded, ready, dead, watching, paused;
    enum OsoUiPhase phase;
    OsoUiPlayer player[4];
} OsoUiFrame;

typedef struct {
    uint64_t generation;
    int x, y; /* head in viewport pixels, origin top left */
    int projected; /* clear if behind camera or projection unavailable */
} OsoUiHead;

typedef struct {
    unsigned seat, hp, max_hp;
    char name[25];
    const char *status;
    int paused;
} OsoUiRow;

enum OsoUiEdge { OSO_UI_LEFT = 1, OSO_UI_RIGHT = 2, OSO_UI_UP = 4, OSO_UI_DOWN = 8 };
typedef struct {
    unsigned seat, edge; /* name and HP from row[seat - 1], edge is an arrow mask */
    int x, y; /* top left of the supplied label box */
} OsoUiPlate;

typedef struct {
    OsoUiFrame frame;
    unsigned local, held, follow;
    uint64_t lease, following_generation, event_id;
    int pause_pending;
    char notice[8][80];
    unsigned count;
} OsoUi;

/* Bind only after the handshake. Use a fresh binding on reconnect. */
int oso_ui_bind(OsoUi *ui, uint64_t session, unsigned seat, uint64_t generation);
/* Returns zero for malformed, foreign, stale or duplicate snapshots. */
int oso_ui_sync(OsoUi *ui, const OsoUiFrame *frame);
int oso_ui_frozen(const OsoUi *ui);
int oso_ui_can_play(const OsoUi *ui);
void oso_ui_rows(const OsoUi *ui, OsoUiRow rows[4]);
/* Call every poll including pause. placed = currently valid camera subjects.
 * Send request bits on a reliable ordered channel with the current lease and
 * revision. ROSTER is local only. Clear pause_pending on explicit denial.
 * Continue polling with zero buttons on release. */
unsigned oso_ui_pad(OsoUi *ui, unsigned buttons, unsigned placed);
/* Session-wide ordered event IDs. Use trusted host text for the current map. */
int oso_ui_event(OsoUi *ui, uint64_t session, uint64_t revision,
                 uint64_t id, const char *text);
int oso_ui_pop(OsoUi *ui, char line[80]);
/* Render the returned count of boxes. Clip names to the supplied box width. */
unsigned oso_ui_plates(const OsoUi *ui, const OsoUiHead head[4],
                       int width, int height, int box_w, int box_h,
                       OsoUiPlate out[3]);
#endif
