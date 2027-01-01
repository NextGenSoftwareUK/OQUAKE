"""Run with python test_echo_receipts.py cc, or pass zig cc on Windows."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

source = (Path(__file__).parent / "Quake/oquake_ogengine_integration.c").read_text(encoding="utf8")
state = source[source.index("/* The sync pump runs on the game thread."):source.index("} oq_door;")+10]
def definition(signature):
    match = re.search(r"^" + re.escape(signature) + r"\s*\(", source, re.MULTILINE)
    if not match:
        raise ValueError(f"Missing function {signature}")
    return match.start()


logic = source[definition("static void OQ_OnUseItemDone"):source.index("\n}", definition("int OQuake_STAR_CheckDoorAccess"))+2]
fixture = r"""
#include <assert.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#define q_strcasecmp _stricmp
#else
#include <strings.h>
#define q_strcasecmp strcasecmp
#endif
#define q_strlcpy(d,s,n) snprintf(d,n,"%s",s)
#define OQUAKE_ITEM_SILVER_KEY "silver_key"
#define OQUAKE_ITEM_GOLD_KEY "gold_key"
#define OGENGINE_SUCCESS 0
typedef struct { const char *name; } item;
typedef struct { item *items; size_t count; } ogengine_item_list_t;
static int ogengine_get_inventory(ogengine_item_list_t **list) { return -1; }
static void ogengine_free_item_list(ogengine_item_list_t *list) {}
static int g_star_initialized=1, requests, result;
static const char *g_star_username="keeper";
static struct {const char *mapname;} cl={"echo_walk"};
static int ogengine_sync_use_item_in_progress(void) {return 0;}
static void ogengine_sync_use_item_start(const char *key,const char *context,void (*done)(void*),void *user) {
    assert(!strcmp(key,"oasis_echo_silver"));
    assert(!strcmp(context,"oquake_door_silver"));
    requests++;
}
static int ogengine_sync_use_item_get_result(int *ok,char *error,size_t n) { *ok=result; return 1; }
static void OQ_SetToastMessage(const char *text) {}
static void OQ_RefreshOverlayFromClient(void) {}
#define Con_Printf printf
"""
cases = r"""
#define USE() OQuake_STAR_CheckDoorAccess("first","oasis_echo_silver")
int main(void) {
    assert(!OQuake_STAR_CheckDoorAccess("first","fake_silver_key"));
    assert(!USE() && !USE() && requests==1);
    OQ_OnUseItemDone(NULL);
    assert(!USE() && requests==2);
    result=1;
    g_star_username="guest";
    OQ_OnUseItemDone(NULL);
    assert(!USE() && requests==3);
    cl.mapname="other";
    OQ_OnUseItemDone(NULL);
    assert(!USE() && requests==4);
    OQ_OnUseItemDone(NULL);
    assert(!OQuake_STAR_CheckDoorAccess("other","oasis_echo_silver"));
    assert(!OQuake_STAR_CheckDoorAccess("first","oasis_echo_gold"));
    assert(!OQuake_STAR_CheckDoorAccess("first","silver_key"));
    assert(USE() && requests==4);
    assert(!USE() && requests==5);
    return 0;
}
"""
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp)/"doors.c"
    path.write_text(fixture + state + logic + cases, encoding="utf8")
    exe = path.with_suffix(".exe")
    subprocess.run([*(sys.argv[1:] or ["cc"]), "-std=c11", "-Wall", "-Werror",
                    str(path), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
