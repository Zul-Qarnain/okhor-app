/* Bridge smoke test: drives the Okhor C ABI exactly as the
 * platform shells do (IBus/TSF/InputMethodKit). Feeds "ami"
 * keystroke by keystroke, checks the live composition is
 * আমি, commits it, and exercises candidates, backspace,
 * layout switch and userdict export/import. Exits 0 only if
 * every check passes; prints FAIL lines otherwise. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "../okhor_abi.h"

static int failures = 0;
static void check(int cond, const char *what) {
    if (!cond) { printf("FAIL: %s\n", what); failures++; }
    else { printf("ok: %s\n", what); }
}
static int32_t get(int32_t (*fn)(uint64_t, uint8_t *, size_t), uint64_t h,
                   char *buf, size_t cap) {
    int32_t n = fn(h, (uint8_t *)buf, cap);
    if (n >= 0 && (size_t)n < cap) buf[n] = '\0'; else if (cap) buf[cap - 1] = '\0';
    return n;
}
int main(void) {
    blood_thread_enter();
    char buf[8192];
    check(okhor_abi_version() == 1, "abi version == 1");

    uint64_t h = okhor_session_new((const uint8_t *)"", 0);
    check(h != 0, "session_new returns a handle");
    check(okhor_feed(h, (const uint8_t *)"a", 1) == 0, "feed a");
    check(okhor_feed(h, (const uint8_t *)"m", 1) == 0, "feed m");
    check(okhor_feed(h, (const uint8_t *)"i", 1) == 0, "feed i");
    int32_t n = get(okhor_composition, h, buf, sizeof buf);
    printf("composition(ami) = %s (%d bytes)\n", buf, n);
    check(strcmp(buf, "আমি") == 0, "ami composes to আমি");
    check(get(okhor_input, h, buf, sizeof buf) >= 0 && strcmp(buf, "ami") == 0,
          "raw input is ami");
    int32_t cc = okhor_candidate_count(h);
    printf("candidates(ami) = %d\n", cc);
    check(cc >= 1, "at least one candidate");
    if (cc >= 1) {
        int32_t m = okhor_candidate(h, 0, (uint8_t *)buf, sizeof buf - 1);
        if (m >= 0) buf[m] = '\0';
        check(strcmp(buf, "আমি") == 0, "candidate 0 is আমি");
    }
    uint64_t h2 = okhor_session_new((const uint8_t *)"", 0);
    const char *word = "bhalo";
    for (const char *p = word; *p; p++)
        okhor_feed(h2, (const uint8_t *)p, 1);
    check(get(okhor_composition, h2, buf, sizeof buf) >= 0 &&
          strcmp(buf, "ভালো") == 0, "bhalo composes to ভালো");
    int32_t cl = okhor_commit(h2, 0, (uint8_t *)buf, sizeof buf - 1);
    if (cl >= 0) buf[cl] = '\0';
    check(strcmp(buf, "ভালো") == 0, "commit(0) yields ভালো");

    /* backspace: feed ami, one backspace leaves am */
    uint64_t h3 = okhor_session_new((const uint8_t *)"", 0);
    okhor_feed(h3, (const uint8_t *)"ami", 3);
    check(okhor_backspace(h3) == 0, "backspace rc");
    check(get(okhor_input, h3, buf, sizeof buf) >= 0 && strcmp(buf, "am") == 0,
          "backspace leaves am");

    /* layout switch recomposes the kept raw input */
    check(okhor_set_layout(h3, (const uint8_t *)"probhat", 7) == 0, "set_layout rc");
    check(get(okhor_input, h3, buf, sizeof buf) >= 0 && strcmp(buf, "am") == 0,
          "layout switch keeps raw input");

    /* userdict export/import round-trip on a fresh session */
    int32_t el = okhor_userdict_export(h2, (uint8_t *)buf, sizeof buf - 1);
    if (el >= 0) buf[el] = '\0';
    printf("userdict after commit = %s", buf);
    check(strstr(buf, "bhalo") != NULL, "commit learned bhalo pair");
    uint64_t h4 = okhor_session_new((const uint8_t *)"", 0);
    check(okhor_userdict_import(h4, (const uint8_t *)buf, strlen(buf)) == 0,
          "userdict_import rc");

    /* learn + bad-handle behaviour */
    check(okhor_learn(h4, (const uint8_t *)"ami", 3,
                      (const uint8_t *)"আমি", strlen("আমি")) == 0, "learn rc");
    check(okhor_feed(0xdeadbeefULL, (const uint8_t *)"x", 1) == -1,
          "bad handle feed returns -1");
    check(okhor_candidate_count(0xdeadbeefULL) == -1,
          "bad handle candidate_count returns -1");

    okhor_free(h); okhor_free(h2); okhor_free(h3); okhor_free(h4);
    blood_thread_leave();
    if (failures) { printf("BRIDGE TEST FAILED (%d)\n", failures); return 1; }
    printf("BRIDGE TEST PASSED\n");
    return 0;
}
