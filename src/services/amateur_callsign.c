#include <string.h>
#include "amateur_callsign.h"

bool amateur_callsign_normalize(const char *text, char call[AMATEUR_CALLSIGN_SIZE])
{
    unsigned n = 0;
    bool letter = false;
    bool digit = false;

    while (*text == ' ') {
        text++;
    }
    while (*text && (*text != ' ')) {
        char c = *text++;
        if ((c >= 'a') && (c <= 'z')) {
            c -= 'a' - 'A';
        }
        bool is_letter = (c >= 'A') && (c <= 'Z');
        bool is_digit = (c >= '0') && (c <= '9');
        if ((n == AMATEUR_CALLSIGN_SIZE - 1) ||
            (!is_letter && !is_digit && ((c != '/') || !n || (call[n - 1] == '/')))) {
            return false;
        }
        call[n++] = c;
        letter |= is_letter;
        digit |= is_digit;
    }
    while (*text == ' ') {
        text++;
    }
    call[n] = '\0';
    return letter && digit && !*text && (call[n - 1] != '/');
}

bool amateur_callsign_strip_portable(char call[AMATEUR_CALLSIGN_SIZE])
{
    char *slash = strrchr(call, '/');

    if (slash && (!strcmp(slash, "/P") || !strcmp(slash, "/M") || !strcmp(slash, "/MM") ||
                  !strcmp(slash, "/AM") || !strcmp(slash, "/QRP"))) {
        *slash = '\0';
        return true;
    }
    return false;
}

// Conservative subset of the ITU Appendix 42 series and the amateur formats in ITU OB 1350.
// A letter-only rule ends immediately before a district digit. Specific district rules take precedence.
// NULL entries reserve overlapping series whose entity this table cannot resolve.
static const struct {
    const char *prefixes;
    const char *entity;
} entities[] = {
    {"AY AZ LU LW", "Argentina"}, {"CE XQ XR", "Chile"}, {"CE0 CE9", NULL},
    {"CX CV CW", "Uruguay"}, {"PP PQ PR PS PT PU PV PW PX PY ZV ZW ZX ZY ZZ", "Brazil"},
    {"PY0", NULL}, {"ZP", "Paraguay"}, {"CP", "Bolivia"}, {"OA OB OC", "Peru"},
    {"HC HD", "Ecuador"}, {"HC8 HD8", "Galapagos"}, {"HJ HK", "Colombia"}, {"HK0", NULL},
    {"YV YW YX YY", "Venezuela"}, {"XE XF", "Mexico"}, {"CM CO", "Cuba"},
    {"AA AB AC AD AE AF AG AI AJ AK K KA KB KC KD KE KF KG KI KJ KK KM KN KO KQ KR KS KT KU KV KW KX KY KZ"
     " N NA NB NC ND NE NF NG NI NJ NK NM NN NO NQ NR NS NT NU NV NW NX NY NZ"
     " W WA WB WC WD WE WF WG WI WJ WK WM WN WO WQ WR WS WT WU WV WW WX WY WZ", "United States"},
    {"AH6 KH6 NH6 WH6", "Hawaii"}, {"AL KL NL WL", "Alaska"},
    {"KP4 NP4 WP4", "Puerto Rico"}, {"KG4", NULL},
    {"VA VB VC VD VE VF VG VO VY", "Canada"},
    {"EA EB EC ED EE EF EG EH", "Spain"}, {"EA8 EB8 EC8 ED8 EE8 EF8 EG8 EH8", "Canary Islands"},
    {"EA9 EB9 EC9 ED9 EE9 EF9 EG9 EH9", "Ceuta and Melilla"},
    {"CT", "Portugal"}, {"CT3", "Madeira"}, {"CU", "Azores"}, {"CT8", "Azores"}, {"CT9", "Madeira"},
    {"DL DA DB DC DD DE DF DG DH DI DJ DK DM DN DO DP DQ DR", "Germany"},
    {"F", "France"}, {"LX", "Luxembourg"}, {"ON OO OP OQ OR OS OT", "Belgium"}, {"PA PB PC PD PE PF PG PH PI", "Netherlands"},
    {"G M", "United Kingdom"}, {"GD MD", "Isle of Man"}, {"GI MI", "Northern Ireland"}, {"GM MM", "Scotland"},
    {"GU MU", "Guernsey"}, {"GW MW", "Wales"}, {"GJ MJ", "Jersey"}, {"EI EJ", "Ireland"},
    {"I IK IU IZ", "Italy"}, {"IS0", "Sardinia"}, {"HB", "Switzerland"}, {"HB0", "Liechtenstein"},
    {"OE", "Austria"}, {"OK OL", "Czechia"}, {"OM", "Slovakia"}, {"HA HG", "Hungary"},
    {"SP SQ SN SO", "Poland"}, {"YO YP YQ YR", "Romania"}, {"LZ", "Bulgaria"}, {"SV SW SX SY SZ", "Greece"},
    {"SV5", "Dodecanese"}, {"SV9", "Crete"}, {"SM SA SB SC SD SE SF SG SH SI SJ SK SL", "Sweden"},
    {"LA LB LC LD LE LF LG LH LI LJ LK LL LM LN", "Norway"}, {"OH", "Finland"}, {"OH0", "Aland Islands"},
    {"OZ OU OV OW", "Denmark"}, {"OX", "Greenland"}, {"OY", "Faroe Islands"}, {"TF", "Iceland"},
    {"JA JB JC JD JE JF JG JH JI JJ JK JL JM JN JO JP JQ JR JS", "Japan"}, {"JD1", NULL},
    {"HL DS DT", "South Korea"}, {"VU", "India"}, {"VU4 VU7", NULL},
    {"VK", "Australia"}, {"VK0 VK9", NULL}, {"ZL", "New Zealand"}, {"ZL7 ZL8 ZL9", NULL},
    {"ZS ZR", "South Africa"}, {"ZS8", NULL},
};

const char *amateur_callsign_entity(const char *text)
{
    char call[AMATEUR_CALLSIGN_SIZE];
    const char *entity = NULL;
    unsigned best = 0;

    if (!amateur_callsign_normalize(text, call)) {
        return NULL;
    }
    (void)amateur_callsign_strip_portable(call);
    size_t len = strlen(call);
    if (!len || strchr(call, '/') || (call[len - 1] < 'A') || (call[len - 1] > 'Z')) {
        return NULL;
    }
    for (unsigned i = 0; i < sizeof(entities) / sizeof(entities[0]); i++) {
        const char *prefix = entities[i].prefixes;
        while (*prefix) {
            size_t n = strcspn(prefix, " ");
            bool district = (prefix[n - 1] >= '0') && (prefix[n - 1] <= '9');
            if ((n > best) && (n < len) && !memcmp(call, prefix, n) &&
                (district || ((call[n] >= '0') && (call[n] <= '9')))) {
                best = n;
                entity = entities[i].entity;
            }
            prefix += n + (prefix[n] == ' ');
        }
    }
    return entity;
}
