#include <c64.h>
#include <cbm.h>

/* boot.S copies the loader to the tape buffer after CINT has cleared the
 * screen. The loader never returns. */
#define CART_LOAD ((void (*)(unsigned char))0x0340)
#define TO_BASIC 0xFF

#define SCREEN_RAM ((unsigned char *)0x0400)
#define KEY_RETURN 13
#define KEY_DOWN 17
#define KEY_UP 145
#define COL_GREEN 5
#define COL_YELLOW 7
#define CHOICES 5

/* Directory order in mkcrt.py: 0 is this menu, then these four. */
static const char *const choice[CHOICES] = {
    "1  WHISPER64 EDITOR",
    "2  W64CONV   SEQ/PRG CONVERTER",
    "3  W64RENUM  RENUMBER BASIC",
    "4  W64LABEL  LABELED CODE TO PRG",
    "5  EXIT TO BASIC",
};

static void puts_at(unsigned char x, unsigned char y, const char *s,
                    unsigned char color) {
    unsigned int pos = (unsigned int)y * 40 + x;

    while (*s) {
        SCREEN_RAM[pos] = (unsigned char)*s++;
        COLOR_RAM[pos] = color;
        pos++;
    }
}

static void center_at(unsigned char y, const char *s) {
    unsigned char len = 0;

    while (s[len])
        len++;
    puts_at((unsigned char)((40 - len) >> 1), y, s, COL_GREEN);
}

static void paint_choices(unsigned char sel) {
    unsigned char i;

    for (i = 0; i < CHOICES; i++)
        puts_at(4, (unsigned char)(5 + i * 2), choice[i],
                i == sel ? COL_YELLOW : COL_GREEN);
}

int main(void) {
    unsigned char sel = 0;
    char c;

    VIC.bordercolor = 12;
    VIC.bgcolor0 = 0;
    /* PETSCII 14: lowercase/uppercase set, so $41-$5A are capitals. */
    cbm_k_chrout(14);
    center_at(0, "WHISPER64 EXTENDED");
    center_at(20, "CRSR UP/DOWN AND RETURN, OR 1-5");
    center_at(22, "SYS 679 RETURNS TO THIS MENU");
    paint_choices(sel);

    for (;;) {
        c = cbm_k_getin();
        if (c >= '1' && c < '1' + CHOICES) {
            sel = (unsigned char)(c - '1');
            paint_choices(sel);
            break;
        }
        if (c == KEY_RETURN)
            break;
        if (c == (char)KEY_UP && sel > 0)
            paint_choices(--sel);
        else if (c == KEY_DOWN && sel < CHOICES - 1)
            paint_choices(++sel);
    }
    CART_LOAD(sel == CHOICES - 1 ? TO_BASIC : (unsigned char)(sel + 1));
}
