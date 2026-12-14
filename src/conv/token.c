#include "w64tools.h"
#include <ctype.h>
#include <string.h>

/* Token order. $80 is END, $CB is GO. INPUT# is before INPUT.
   PRINT# is before PRINT. GOTO is before GO. Do not sort. */
static const char *keywords[] = {
    "END", "FOR", "NEXT", "DATA", "INPUT#", "INPUT", "DIM", "READ", "LET", "GOTO",
    "RUN", "IF", "RESTORE", "GOSUB", "RETURN", "REM", "STOP", "ON", "WAIT", "LOAD",
    "SAVE", "VERIFY", "DEF", "POKE", "PRINT#", "PRINT", "CONT", "LIST", "CLR", "CMD",
    "SYS", "OPEN", "CLOSE", "GET", "NEW", "TAB(", "TO", "FN", "SPC(", "THEN",
    "NOT", "STEP", "+", "-", "*", "/", "^", "AND", "OR", ">",
    "=", "<", "SGN", "INT", "ABS", "USR", "FRE", "POS", "SQR", "RND",
    "LOG", "EXP", "COS", "SIN", "TAN", "ATN", "PEEK", "LEN", "STR$", "VAL",
    "ASC", "CHR$", "LEFT$", "RIGHT$", "MID$", "GO",
    NULL
};

static int keyword_at(const unsigned char *s, const char *kw) {
    int n = 0;

    while (*kw) {
        if (*s != (unsigned char)*kw)
            return 0;
        s++;
        kw++;
        n++;
    }
    return n;
}

int conv_keyword_len(const unsigned char *s, unsigned int len, unsigned int i) {
    int k;

    if (i >= len)
        return 0;
    for (k = 0; keywords[k] != NULL; k++) {
        const char *kw = keywords[k];
        unsigned int n = 0;
        unsigned int p = i;
        unsigned char last = 0;

        while (kw[n]) {
            if (p >= len || s[p] != (unsigned char)kw[n])
                break;
            last = (unsigned char)kw[n];
            p++;
            n++;
        }
        if (kw[n])
            continue;
        if ((last >= 'A' && last <= 'Z') || (last >= '0' && last <= '9')) {
            if (p < len) {
                unsigned char c = s[p];

                if (c >= 'A' && c <= 'Z')
                    continue;
            }
        }
        return (int)n;
    }
    return 0;
}

int conv_tokenize(const char *line, unsigned int *line_no,
                  unsigned char *out, int cap) {
    const unsigned char *s;
    unsigned int num = 0;
    int n = 0;
    int quote = 0;
    int rem = 0;
    int data = 0;

    while (*line == ' ')
        line++;
    if (*line == '\0')
        return -1;
    if (!isdigit((unsigned char)*line))
        return -2;

    while (isdigit((unsigned char)*line)) {
        unsigned int digit = (unsigned char)*line - '0';
        if (num > 63999u / 10 || (num == 63999u / 10 && digit > 63999u % 10))
            return -3;
        num = num * 10 + digit;
        line++;
    }
    /* ROM crunch starts at the first non-space. A stored space would LIST as two. */
    while (*line == ' ')
        line++;

    s = (const unsigned char *)line;
    while (*s) {
        int k;

        /* A quote ends DATA only for a colon outside the quotes.
           The quote check has to run before the DATA check. */
        if (n >= cap)
            return -4;
        if (rem) {
            out[n++] = *s++;
            continue;
        }
        if (quote) {
            out[n++] = *s;
            if (*s == '"')
                quote = 0;
            s++;
            continue;
        }
        if (*s == '"') {
            out[n++] = '"';
            quote = 1;
            s++;
            continue;
        }
        if (data) {
            if (*s == ':')
                data = 0;
            out[n++] = *s++;
            continue;
        }
        if (*s == '?') {
            out[n++] = 0x99;
            s++;
            continue;
        }
        for (k = 0; keywords[k] != NULL; k++) {
            int len = keyword_at(s, keywords[k]);
            if (!len)
                continue;
            out[n++] = (unsigned char)(0x80 + k);
            s += len;
            if (out[n - 1] == 0x8F)
                rem = 1;
            else if (out[n - 1] == 0x83)
                data = 1;
            break;
        }
        if (keywords[k] == NULL)
            out[n++] = *s++;
    }
    /* LINKPRG skips the first text byte when it looks for the line's 0,
       so an empty line takes the next line's header as its text. */
    if (n == 0)
        out[n++] = ':';

    *line_no = num;
    return n;
}

static int strip_letter(unsigned char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

static int strip_name(unsigned char c) {
    return strip_letter(c) || (c >= '0' && c <= '9');
}

/* 1 when the colon at colon_at is the label colon for this head. */
static int strip_label_colon(const unsigned char *s, unsigned int colon_at) {
    unsigned int i = 0;
    unsigned int start;
    unsigned int n = 0;

    while (i < colon_at && s[i] == ' ')
        i++;
    if (i >= colon_at || !strip_letter(s[i]))
        return 0;
    start = i;
    while (i < colon_at && strip_name(s[i])) {
        n++;
        i++;
    }
    if (n == 0 || i != colon_at || s[i] != ':')
        return 0;
    if (conv_keyword_len(s, colon_at + 1, start) == (int)n)
        return 0;
    return 1;
}

void conv_strip_rem(char *line) {
    unsigned char *s = (unsigned char *)line;
    unsigned int len = 0;
    unsigned int i = 0;
    int quote = 0;
    int data = 0;

    while (s[len])
        len++;
    while (i < len) {
        int n;

        if (quote) {
            if (s[i] == '"')
                quote = 0;
            i++;
            continue;
        }
        if (s[i] == '"') {
            quote = 1;
            i++;
            continue;
        }
        if (data) {
            if (s[i] == ':')
                data = 0;
            i++;
            continue;
        }
        n = conv_keyword_len(s, len, i);
        if (n == 3 && s[i] == 'R' && s[i + 1] == 'E' && s[i + 2] == 'M')
            break;
        if (n == 4 && s[i] == 'D' && s[i + 1] == 'A' &&
            s[i + 2] == 'T' && s[i + 3] == 'A') {
            data = 1;
            i = i + 4;
            continue;
        }
        i++;
    }
    if (i >= len)
        return;
    while (i > 0 && s[i - 1] == ' ')
        i--;
    if (i > 0 && s[i - 1] == ':') {
        if (!strip_label_colon(s, i - 1)) {
            i--;
            while (i > 0 && s[i - 1] == ' ')
                i--;
        }
    }
    s[i] = 0;
}

int conv_format_line(unsigned int line_no, const unsigned char *stmt, int slen,
                     char *text, int cap, int *truncated) {
    char num[8];
    int nlen = 0;
    int pos;
    int mark;
    int state;
    int started;
    int i;

    /* A colon inside quotes, REM, or a quoted DATA item is not a statement
       break. The editor line stops on the last real break that fits. */
    *truncated = 0;
    {
        unsigned int v = line_no;
        char rev[8];
        int r = 0;
        if (v == 0)
            rev[r++] = '0';
        while (v) {
            rev[r++] = (char)('0' + (v % 10));
            v /= 10;
        }
        while (r > 0)
            num[nlen++] = rev[--r];
    }
    num[nlen] = '\0';
    if (nlen >= cap) {
        *truncated = 1;
        return -1;
    }

    pos = 0;
    for (i = 0; i < nlen; i++)
        text[pos++] = num[i];
    mark = -1;
    state = 0;
    started = 0;
    for (i = 0; i < slen; i++) {
        unsigned char b = stmt[i];
        char piece[8];
        int plen;
        int sep;
        int gap;
        int k;
        int old = state;
        int next = old;

        sep = (b == ':' && (old == 0 || old == 3));
        if (old == 2 || old == 4 || old == 3 || old == 1) {
            piece[0] = (char)b;
            plen = 1;
            if (old == 4 && b == '"')
                next = 3;
            else if (old == 3 && b == '"')
                next = 4;
            else if (old == 3 && b == ':')
                next = 0;
            else if (old == 1 && b == '"')
                next = 0;
        } else if (b == '"') {
            next = 1;
            piece[0] = '"';
            plen = 1;
        } else if (b >= 0x80 && b <= 0xCB) {
            const char *kw = keywords[b - 0x80];
            plen = 0;
            while (kw[plen] && plen < 7) {
                piece[plen] = kw[plen];
                plen++;
            }
            if (b == 0x8F)
                next = 2;
            else if (b == 0x83)
                next = 3;
        } else {
            piece[0] = (char)b;
            plen = 1;
        }
        gap = (!started && piece[0] != ' ') ? 1 : 0;
        if (pos + gap + plen >= cap) {
            *truncated = 1;
            /* The colon itself did not fit. The statement before it did. */
            if (sep) {
                text[pos] = '\0';
                return pos;
            }
            if (mark < 0) {
                text[0] = '\0';
                return -1;
            }
            text[mark] = '\0';
            return mark;
        }
        if (gap)
            text[pos++] = ' ';
        for (k = 0; k < plen; k++)
            text[pos++] = piece[k];
        started = 1;
        state = next;
        if (sep)
            mark = pos - 1;
    }
    text[pos] = '\0';
    return pos;
}

int conv_seq_byte(int c) {
    if (c == 10)
        return 13;
    return c;
}
