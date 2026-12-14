// SOURCE src/platform/resources.c load_cursor_or_icon
// LoadCursorA and LoadIconA give a program's own cursors and icons shared, as
// Windows does: loading the same one again gives the same handle, and
// DestroyCursor/DestroyIcon leave it (a stock object).  The game loads its
// cursor each time it changes one (wnd_obj_set_cursor: the map's, the edge
// scrolling arrows, Go To, the parachutes); a new cursor each time took a new
// host cursor each time, until the host's table was full and the pointer
// stopped changing (the parachute or Go To cursor not shown).
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>

// resources.c is C: its allocations convert as C's do.
struct AnyPtr {
    void *p;
    template <class T> operator T *() const { return (T *)p; }
};
#define calloc(n, size) (AnyPtr{std::calloc(n, size)})
#define malloc(size) (AnyPtr{std::malloc(size)})

typedef void *HINSTANCE;
typedef const char *LPCSTR;
typedef uint32_t Handle;
typedef Handle HCURSOR;
#define IS_INTRESOURCE(p) ((uintptr_t)(p) >> 16 == 0)
enum ObjType { OBJ_CURSOR = 12 };
struct Module { int id; };
struct Bitmap { int w, h; };
struct Cursor { Bitmap *image, *mask; int hx, hy, host; };

static Module game_module = {1}, other_module = {2};
static HINSTANCE const game_inst = (HINSTANCE)0x400000, other_inst = (HINSTANCE)0x10000000;
static Module *module_of(HINSTANCE h) { return h == other_inst ? &other_module : &game_module; }

// The game's resources: cursors 0x1fe and 0x202, icon 0x202, in its module;
// cursor 0x202 in the other module too.
static const unsigned char image_bytes[4] = {};
static const unsigned char *group_image(Module *m, LPCSTR name, int cursor, int *hx, int *hy)
{
    uintptr_t id = (uintptr_t)name;
    if (!IS_INTRESOURCE(name))
        return strcmp(name, "NAMED") ? nullptr : image_bytes;
    if (id == 0x202 || (m == &game_module && cursor && id == 0x1fe)) {
        *hx = 17;
        *hy = 23;
        return image_bytes;
    }
    return nullptr;
}
static int exe_missing(HINSTANCE) { return 0; }
static Cursor *synth_cursor(int, int) { return nullptr; }
static int images_built;
static Bitmap *dib_to_bitmap(const unsigned char *, int, Bitmap **mask)
{
    images_built++;
    *mask = new Bitmap{32, 32};
    return new Bitmap{32, 32};
}

static std::map<Handle, Cursor *> objects;
static std::set<Handle> stock;
static Handle next_handle = (OBJ_CURSOR << 16) | 1;
static Handle obj_new(ObjType, void *obj) { objects[next_handle] = (Cursor *)obj; return next_handle++; }
static void obj_set_stock(Handle h) { stock.insert(h); }
static const HCURSOR ARROW = 0xa77;
static HCURSOR system_cursor(int id) { assert(id == 32512); return ARROW; }

#include "production.inc"

int main()
{
    HCURSOR a = load_cursor_or_icon(game_inst, (LPCSTR)0x202, 1);
    HCURSOR b = load_cursor_or_icon(game_inst, (LPCSTR)0x202, 1);
    std::printf("parachute loaded twice: %#x, %#x; images built %d\n", a, b, images_built);
    assert(a && a == b);
    assert(images_built == 1);
    assert(objects[a]->hx == 17 && objects[a]->hy == 23);
    assert(stock.count(a));                     // DestroyCursor leaves it

    // Others are their own.
    HCURSOR go = load_cursor_or_icon(game_inst, (LPCSTR)0x1fe, 1);
    HCURSOR icon = load_cursor_or_icon(game_inst, (LPCSTR)0x202, 0);
    HCURSOR other = load_cursor_or_icon(other_inst, (LPCSTR)0x202, 1);
    assert(go != a && icon != a && other != a && icon != other);
    assert(load_cursor_or_icon(game_inst, (LPCSTR)0x1fe, 1) == go);
    assert(load_cursor_or_icon(game_inst, (LPCSTR)0x202, 0) == icon);
    assert(load_cursor_or_icon(other_inst, (LPCSTR)0x202, 1) == other);
    assert(images_built == 4);

    // A cursor by name: shared too, the name compared, not where it is.
    char name1[] = "NAMED", name2[] = "NAMED";
    HCURSOR n = load_cursor_or_icon(game_inst, name1, 1);
    assert(n && load_cursor_or_icon(game_inst, name2, 1) == n);

    // Many changes of cursor make no more.
    for (int i = 0; i < 1000; i++)
        load_cursor_or_icon(game_inst, (LPCSTR)(uintptr_t)(i & 1 ? 0x202 : 0x1fe), 1);
    assert(images_built == 5);

    // A cursor not there: the arrow, as before.
    assert(load_cursor_or_icon(game_inst, (LPCSTR)0x999, 1) == ARROW);
    assert(load_cursor_or_icon(game_inst, (LPCSTR)0x999, 0) == 0);
    return 0;
}
