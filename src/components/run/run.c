#include "run.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"
#ifdef ESP_PLATFORM
#include "esp_attr.h"
#define FAR EXT_RAM_BSS_ATTR
#else
#define FAR
#endif

#define CAP (512 * 1024)
#define OPEN_US 1500000
#define CALL_US 400000

static const run_port_t *P;
static lua_State *L;
static run_list_t *front, *back;
static size_t used, peak;
static int64_t limit;
static int every;
static char error[120];
FAR static char data[RUN_DATA];
static bool changed;

static const char *const COLOR[] = { "black", "white", "green", "blue", "red", "amber", "dim", "dark", NULL };

int run_color(const char *name)
{
    for (int i = 0; COLOR[i]; i++) if (!strcmp(COLOR[i], name)) return i;
    return -1;
}

static void *alloc(void *ud, void *p, size_t was, size_t n)
{
    if (!p) was = 0;
    if (!n) {
        if (p) P->release(p);
        used -= was;
        return NULL;
    }
    if (n > was && used + (n - was) > CAP) return NULL;
    void *q = P->alloc(p, n);
    if (!q) return NULL;
    used = used - was + n;
    if (used > peak) peak = used;
    return q;
}

static void watch(lua_State *l, lua_Debug *d)
{
    if (P->now_us() < limit) return;
    lua_sethook(l, watch, LUA_MASKCOUNT, 1);
    luaL_error(l, "took too long");
}

static void failed(void)
{
    const char *e = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "unknown error";
    const char *cut = strstr(e, "]:");
    snprintf(error, sizeof error, "%s", cut ? cut + 2 : e);
    lua_settop(L, 0);
}

static bool call(lua_CFunction f, const char *name, int args, int a, int b, int64_t us)
{
    lua_settop(L, 0);
    lua_pushcfunction(L, f);
    lua_pushlightuserdata(L, (void *)name);
    lua_pushinteger(L, a);
    lua_pushinteger(L, b);
    lua_pushinteger(L, args);
    limit = P->now_us() + us;
    lua_sethook(L, watch, LUA_MASKCOUNT, 1000);
    if (lua_pcall(L, 4, 0, 0) == LUA_OK) return true;
    failed();
    return false;
}

static int enter(lua_State *l)
{
    int args = (int)lua_tointeger(l, 4);
    if (lua_getglobal(l, lua_touserdata(l, 1)) != LUA_TFUNCTION) return 0;
    for (int i = 0; i < args; i++) lua_pushvalue(l, 2 + i);
    lua_call(l, args, 0);
    return 0;
}

static int main_part(lua_State *l)
{
    lua_getfield(l, LUA_REGISTRYINDEX, "app");
    lua_call(l, 0, 0);
    return 0;
}

static int load_part(lua_State *l)
{
    if (luaL_loadbufferx(l, lua_touserdata(l, 1), (size_t)lua_tointeger(l, 2), "=[app]", "t") != LUA_OK) return lua_error(l);
    lua_setfield(l, LUA_REGISTRYINDEX, "app");
    return 0;
}

static int whole(lua_State *l, int i)
{
    lua_Number v = luaL_checknumber(l, i);
    return v > 2000 ? 2000 : v < -2000 ? -2000 : v == v ? (int)v : 0;
}

static int color(lua_State *l, int i, int normal)
{
    if (lua_isnoneornil(l, i)) return normal;
    return luaL_checkoption(l, i, NULL, COLOR);
}

static run_op_t *add(lua_State *l, int op)
{
    if (back->ops >= RUN_OPS) luaL_error(l, "too much on screen");
    run_op_t *o = &back->op[back->ops++];
    memset(o, 0, sizeof *o);
    o->op = op;
    return o;
}

static int words(lua_State *l, int i)
{
    size_t n;
    const char *s = luaL_tolstring(l, i, &n);
    if (n > 63) n = 63;
    if (back->used + n + 1 > RUN_TEXT) luaL_error(l, "too much text");
    int at = back->used;
    for (size_t k = 0; k < n; k++) {
        unsigned char c = s[k];
        back->text[at + k] = c < 32 || c > 126 ? '?' : c >= 'a' && c <= 'z' ? c - 32 : c;
    }
    back->text[at + n] = 0;
    back->used += n + 1;
    lua_pop(l, 1);
    return at;
}

static void place(lua_State *l, run_op_t *o)
{
    o->x = whole(l, 1);
    o->y = whole(l, 2);
    o->w = whole(l, 3);
    o->h = whole(l, 4);
}

static int l_box(lua_State *l)
{
    run_op_t *o = add(l, OP_BOX);
    place(l, o);
    o->color = color(l, 5, RC_GREEN);
    return 0;
}

static int l_line(lua_State *l)
{
    run_op_t *o = add(l, OP_LINE);
    place(l, o);
    o->a = whole(l, 5);
    o->color = color(l, 6, RC_GREEN);
    return 0;
}

static int l_disc(lua_State *l)
{
    run_op_t *o = add(l, OP_DISC);
    o->x = whole(l, 1);
    o->y = whole(l, 2);
    o->a = whole(l, 3);
    o->color = color(l, 4, RC_GREEN);
    return 0;
}

static int l_ring(lua_State *l)
{
    run_op_t *o = add(l, OP_RING);
    o->x = whole(l, 1);
    o->y = whole(l, 2);
    o->w = whole(l, 3);
    o->a = whole(l, 4);
    lua_Number part = luaL_optnumber(l, 5, 1);
    o->b = part >= 0 && part <= 1 ? part : part > 1 ? 1 : 0;
    o->color = color(l, 6, RC_GREEN);
    return 0;
}

static int l_text(lua_State *l)
{
    static const char *const A[] = { "left", "center", "right", NULL };
    run_op_t *o = add(l, OP_TEXT);
    o->x = whole(l, 1);
    o->y = whole(l, 2);
    int h = whole(l, 3);
    o->h = h < 20 ? 20 : h > 120 ? 120 : h;
    o->text = words(l, 4);
    o->color = color(l, 5, RC_WHITE);
    o->align = luaL_checkoption(l, 6, "center", A);
    return 0;
}

static int l_key(lua_State *l)
{
    run_op_t *o = add(l, OP_KEY);
    place(l, o);
    if (o->w < 44) o->w = 44;
    if (o->h < 44) o->h = 44;
    o->text = words(l, 5);
    o->id = whole(l, 6);
    o->color = color(l, 7, RC_GREEN);
    return 0;
}

static int l_every(lua_State *l)
{
    int ms = (int)luaL_checkinteger(l, 1);
    every = ms <= 0 ? 0 : ms < 50 ? 50 : ms > 60000 ? 60000 : ms;
    return 0;
}

static int l_buzz(lua_State *l) { P->buzz(); return 0; }

static int l_clock(lua_State *l)
{
    int h = 0, m = 0, s = 0, b = 0;
    P->clock(&h, &m, &s, &b);
    lua_pushinteger(l, h);
    lua_pushinteger(l, m);
    lua_pushinteger(l, s);
    lua_pushinteger(l, b);
    return 4;
}

static const char *key_name(lua_State *l)
{
    const char *k = luaL_checkstring(l, 1);
    size_t n = strlen(k);
    bool ok = n > 0 && n <= 16;
    for (size_t i = 0; i < n; i++) ok &= (k[i] >= 'a' && k[i] <= 'z') || (k[i] >= '0' && k[i] <= '9');
    luaL_argcheck(l, ok, 1, "use 1 to 16 of a-z and 0-9");
    return k;
}

static int find_key(const char *k, int *len)
{
    size_t n = strlen(k);
    for (const char *p = data; *p;) {
        const char *e = strchr(p, '\n');
        int m = e ? (int)(e - p) + 1 : (int)strlen(p);
        if (!strncmp(p, k, n) && p[n] == '=') { *len = m; return (int)(p - data); }
        p += m;
    }
    return -1;
}

static int l_save(lua_State *l)
{
    const char *k = key_name(l);
    size_t n;
    int m, at;
    const char *v = luaL_tolstring(l, 2, &n);
    luaL_argcheck(l, n < 512 && strlen(v) == n && !strpbrk(v, "\r\n"), 2, "cannot save this");
    if ((at = find_key(k, &m)) >= 0) memmove(data + at, data + at + m, strlen(data + at + m) + 1);
    size_t was = strlen(data);
    if (was + strlen(k) + n + 3 > sizeof data) return luaL_error(l, "saved too much");
    snprintf(data + was, sizeof data - was, "%s=%s\n", k, v);
    changed = true;
    return 0;
}

static int l_recall(lua_State *l)
{
    const char *k = key_name(l);
    int m, at = find_key(k, &m), skip = (int)strlen(k) + 1;
    if (at >= 0) lua_pushlstring(l, data + at + skip, m - skip - (data[at + m - 1] == '\n'));
    else lua_settop(l, 2);
    return 1;
}

void run_data_set(const char *text) { snprintf(data, sizeof data, "%s", text ? text : ""); changed = false; }
const char *run_data(void) { return data; }
bool run_data_changed(void) { bool c = changed; changed = false; return c; }

static int build(lua_State *l)
{
    static const luaL_Reg LIB[] = { { "_G", luaopen_base }, { "string", luaopen_string }, { "table", luaopen_table }, { "math", luaopen_math }, { NULL, NULL } };
    static const luaL_Reg API[] = { { "box", l_box }, { "line", l_line }, { "disc", l_disc }, { "ring", l_ring }, { "text", l_text }, { "key", l_key },
                                    { "every", l_every }, { "buzz", l_buzz }, { "clock", l_clock }, { "save", l_save }, { "recall", l_recall }, { NULL, NULL } };
    static const char *const OUT[] = { "dofile", "loadfile", "load", "print", "warn", "collectgarbage", NULL };
    for (const luaL_Reg *r = LIB; r->func; r++) {
        luaL_requiref(l, r->name, r->func, 1);
        lua_pop(l, 1);
    }
    for (int i = 0; OUT[i]; i++) {
        lua_pushnil(l);
        lua_setglobal(l, OUT[i]);
    }
    for (const luaL_Reg *r = API; r->func; r++) lua_register(l, r->name, r->func);
    lua_getglobal(l, "string");
    lua_pushnil(l);
    lua_setfield(l, -2, "dump");
    lua_getglobal(l, "math");
    lua_getfield(l, -1, "randomseed");
    lua_pushinteger(l, (lua_Integer)P->random());
    lua_call(l, 1, 0);
    return 0;
}

void run_init(const run_port_t *port) { P = port; }

void run_close(void)
{
    if (L) lua_close(L);
    L = NULL;
    every = 0;
    if (front) P->release(front);
    if (back) P->release(back);
    front = back = NULL;
}

bool run_open(const char *source, size_t n)
{
    run_close();
    error[0] = 0;
    used = peak = 0;
    front = P->alloc(NULL, sizeof *front);
    back = P->alloc(NULL, sizeof *back);
    if (front) front->ops = front->used = 0;
    L = front && back ? lua_newstate(alloc, NULL, P->random()) : NULL;
    if (!L) {
        run_close();
        snprintf(error, sizeof error, "not enough memory");
        return false;
    }
    back->ops = back->used = 0;
    return call(build, NULL, 0, 0, 0, OPEN_US) && call(load_part, source, 0, (int)n, 0, OPEN_US) && call(main_part, NULL, 0, 0, 0, OPEN_US) && run_draw();
}

bool run_draw(void)
{
    if (!L || error[0]) return false;
    back->ops = back->used = 0;
    if (!call(enter, "draw", 0, 0, 0, CALL_US)) return false;
    run_list_t *t = front;
    front = back;
    back = t;
    return true;
}

static bool then_draw(const char *name, int args, int a, int b)
{
    if (!L || error[0]) return false;
    back->ops = back->used = 0;
    return call(enter, name, args, a, b, CALL_US) && run_draw();
}

bool run_press(int id) { return then_draw("press", 1, id, 0); }
bool run_touch(int x, int y) { return then_draw("touch", 2, x, y); }
bool run_tick(void) { return then_draw("tick", 0, 0, 0); }
int run_every(void) { return L && !error[0] ? every : 0; }
const char *run_error(void) { return error; }
const run_list_t *run_list(void) { return front; }
size_t run_peak(void) { return peak; }

static bool field(const char *s, size_t n, const char *name, char *out, size_t max)
{
    size_t k = strlen(name);
    for (size_t i = 0; i < n && i < 600;) {
        size_t e = i;
        while (e < n && s[e] != '\n' && s[e] != '\r') e++;
        if (e - i < 3 || memcmp(s + i, "-- ", 3)) return false;
        if (e - i > 3 + k + 2 && !memcmp(s + i + 3, name, k) && !memcmp(s + i + 3 + k, ": ", 2)) {
            size_t a = i + 5 + k, m = e - a < max - 1 ? e - a : max - 1;
            for (size_t j = 0; j < m; j++) {
                unsigned char c = s[a + j];
                out[j] = c < 32 || c > 126 ? '?' : c >= 'a' && c <= 'z' && strcmp(name, "color") ? c - 32 : c;
            }
            out[m] = 0;
            return true;
        }
        while (e < n && (s[e] == '\n' || s[e] == '\r')) e++;
        i = e;
    }
    return false;
}

const char *const run_kinds[RUN_KINDS] = { "TOOLS", "MONEY", "FITNESS", "GAMES", "TRAVEL", "RADIO", "OTHER" };

int run_kind(const char *name)
{
    for (int i = 0; i < RUN_OTHER; i++) if (!strcmp(name, run_kinds[i])) return i;
    return RUN_OTHER;
}

bool run_info(const char *s, size_t n, run_info_t *o)
{
    char v[12];
    if (!field(s, n, "name", o->name, sizeof o->name)) return false;
    if (!field(s, n, "about", o->about, sizeof o->about)) o->about[0] = 0;
    o->version = field(s, n, "version", v, sizeof v) ? atoi(v) : 1;
    o->api = field(s, n, "api", v, sizeof v) ? atoi(v) : 1;
    o->color = field(s, n, "color", v, sizeof v) ? run_color(v) : -1;
    if (o->color < 0) o->color = RC_GREEN;
    o->kind = field(s, n, "kind", v, sizeof v) ? run_kind(v) : RUN_OTHER;
    if (!field(s, n, "author", o->author, sizeof o->author)) o->author[0] = 0;
    return true;
}
