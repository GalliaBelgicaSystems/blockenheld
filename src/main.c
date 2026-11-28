#include <neslib.h>
#include <stdint.h>
#include <string.h>

/*
 * EverBlocks Duo — NES homebrew source prototype
 * Code: Licensed under the EUPL-1.2 (see ../LICENSE).
 * Assets (tiles/art): CC BY 4.0.
 *
 * Controller:
 *   D-pad = move, A = rotate, B = hard drop
 *   SELECT = hold/swap, START = pause
 *
 * P1 uses pad 0. P2 uses pad 1.
 */

#define W 10
#define H 20
#define EMPTY 0
#define GARBAGE 8
#define MODE_MENU 0
#define MODE_SOLO 1
#define MODE_VERSUS 2
#define MODE_PAUSE 3
#define MODE_GAMEOVER 4

#define BTN_A      PAD_A
#define BTN_B      PAD_B
#define BTN_SELECT PAD_SELECT
#define BTN_START  PAD_START
#define BTN_UP     PAD_UP
#define BTN_DOWN   PAD_DOWN
#define BTN_LEFT   PAD_LEFT
#define BTN_RIGHT  PAD_RIGHT

typedef struct {
    unsigned char grid[H][W];
    signed char x, y;
    unsigned char type, rot, next, held;
    unsigned char can_hold;
    unsigned char level, lines;
    unsigned int score;
    unsigned char over;
    unsigned char fall_tick;
    unsigned char lock_tick;
    unsigned char bag[7], bag_pos;
} Player;

#pragma bss-name (push,"ZEROPAGE")
#pragma data-name (push,"ZEROPAGE")
unsigned char oam_off;
#pragma data-name(pop)
#pragma bss-name (pop)

static Player p1, p2;
static unsigned char mode = MODE_MENU;
static unsigned char menu_choice = 0;
static unsigned char pad1, pad2, old1, old2;
static unsigned char frame_count;
static unsigned char winner;
static unsigned char dirty;

/* Seven tetrominoes: I O T S Z J L. Coordinates are normalized per rotation. */
static const unsigned char shapes[7][4][4][2] = {
    {{{0,1},{1,1},{2,1},{3,1}},{{2,0},{2,1},{2,2},{2,3}},{{0,2},{1,2},{2,2},{3,2}},{{1,0},{1,1},{1,2},{1,3}}},
    {{{1,0},{2,0},{1,1},{2,1}},{{1,0},{2,0},{1,1},{2,1}},{{1,0},{2,0},{1,1},{2,1}},{{1,0},{2,0},{1,1},{2,1}}},
    {{{1,0},{0,1},{1,1},{2,1}},{{1,0},{1,1},{2,1},{1,2}},{{0,1},{1,1},{2,1},{1,2}},{{1,0},{0,1},{1,1},{1,2}}},
    {{{1,0},{2,0},{0,1},{1,1}},{{1,0},{1,1},{2,1},{2,2}},{{1,1},{2,1},{0,2},{1,2}},{{0,0},{0,1},{1,1},{1,2}}},
    {{{0,0},{1,0},{1,1},{2,1}},{{2,0},{1,1},{2,1},{1,2}},{{0,1},{1,1},{1,2},{2,2}},{{1,0},{0,1},{1,1},{0,2}}},
    {{{0,0},{0,1},{1,1},{2,1}},{{1,0},{2,0},{1,1},{1,2}},{{0,1},{1,1},{2,1},{2,2}},{{1,0},{1,1},{0,2},{1,2}}},
    {{{2,0},{0,1},{1,1},{2,1}},{{1,0},{1,1},{1,2},{2,2}},{{0,1},{1,1},{2,1},{0,2}},{{0,0},{1,0},{1,1},{1,2}}}
};

static unsigned char rnd(unsigned char n) {
    frame_count = (unsigned char)(frame_count * 33u + 17u);
    return (unsigned char)(frame_count % n);
}
static void shuffle_bag(Player *p) {
    unsigned char i, j, t;
    for (i=0;i<7;i++) p->bag[i]=i;
    for (i=6;i>0;i--) {
        j=rnd(i+1); t=p->bag[i]; p->bag[i]=p->bag[j]; p->bag[j]=t;
    }
    p->bag_pos=0;
}
static unsigned char next_type(Player *p) {
    if (p->bag_pos>=7) shuffle_bag(p);
    return p->bag[p->bag_pos++];
}
static unsigned char collision(Player *p, signed char x, signed char y, unsigned char rot) {
    unsigned char i, cx, cy;
    for (i=0;i<4;i++) {
        cx=shapes[p->type][rot][i][0]; cy=shapes[p->type][rot][i][1];
        if ((signed char)(x+cx)<0 || x+cx>=W || y+cy>=H) return 1;
        if ((signed char)(y+cy)>=0 && p->grid[(unsigned char)(y+cy)][(unsigned char)(x+cx)]) return 1;
    }
    return 0;
}
static void spawn(Player *p) {
    p->type=p->next; p->next=next_type(p); p->rot=0; p->x=3; p->y=-1;
    p->can_hold=1; p->lock_tick=0;
    if (collision(p,p->x,p->y,p->rot)) p->over=1;
}
static void init_player(Player *p) {
    memset(p,0,sizeof(Player));
    p->level=1; p->held=255;
    shuffle_bag(p);
    p->next=next_type(p);
    spawn(p);
}
static void shift_piece(Player *p, signed char dx) {
    if (!collision(p,p->x+dx,p->y,p->rot)) p->x+=dx;
}
static void rotate_piece(Player *p) {
    unsigned char nr=(p->rot+1)&3;
    /* Small, deterministic wall-kick set: center, left, right. */
    if (!collision(p,p->x,p->y,nr)) p->rot=nr;
    else if (!collision(p,p->x-1,p->y,nr)) { p->x--; p->rot=nr; }
    else if (!collision(p,p->x+1,p->y,nr)) { p->x++; p->rot=nr; }
}
static void hold_piece(Player *p) {
    unsigned char t;
    if (!p->can_hold) return;
    if (p->held==255) { p->held=p->type; spawn(p); }
    else { t=p->type; p->type=p->held; p->held=t; p->rot=0; p->x=3; p->y=-1; }
    p->can_hold=0;
}
static void add_garbage(Player *p) {
    unsigned char y,x,hole;
    hole=rnd(W);
    for (y=0;y<H-1;y++) for (x=0;x<W;x++) p->grid[y][x]=p->grid[y+1][x];
    for (x=0;x<W;x++) p->grid[H-1][x]=(x==hole)?EMPTY:GARBAGE;
    if (collision(p,p->x,p->y,p->rot)) p->over=1;
}
static void lock_piece(Player *p, unsigned char player_no) {
    unsigned char i,x,y,cleared=0,yy;
    for (i=0;i<4;i++) {
        x=(unsigned char)(p->x+shapes[p->type][p->rot][i][0]);
        y=(unsigned char)(p->y+shapes[p->type][p->rot][i][1]);
        if ((signed char)y<0) { p->over=1; return; }
        p->grid[y][x]=p->type+1;
    }
    yy=H-1;
    while (1) {
        unsigned char full=1;
        for (x=0;x<W;x++) if (!p->grid[yy][x]) full=0;
        if (full) {
            for (y=yy;y>0;y--) for (x=0;x<W;x++) p->grid[y][x]=p->grid[y-1][x];
            for (x=0;x<W;x++) p->grid[0][x]=0;
            cleared++;
        } else {
            if (yy==0) break;
            yy--;
        }
    }
    if (cleared) {
        static const unsigned int points[5]={0,100,300,500,800};
        p->score+=(unsigned int)points[cleared]*p->level;
        p->lines+=cleared;
        p->level=1+(p->lines/10);
        if (mode==MODE_VERSUS && cleared>=2) {
            Player *other=(player_no==1)?&p2:&p1;
            unsigned char attack=(cleared==2)?1:((cleared==3)?2:4);
            while (attack--) add_garbage(other);
        }
    }
    spawn(p);
}
static void hard_drop(Player *p, unsigned char player_no) {
    while (!collision(p,p->x,p->y+1,p->rot)) p->y++;
    lock_piece(p,player_no);
}
static void update_player(Player *p, unsigned char pad, unsigned char old, unsigned char player_no) {
    unsigned char pressed=(unsigned char)(pad & (unsigned char)~old);
    if (pressed & BTN_LEFT) shift_piece(p,-1);
    if (pressed & BTN_RIGHT) shift_piece(p,1);
    if (pressed & BTN_A) rotate_piece(p);
    if (pressed & BTN_SELECT) hold_piece(p);
    if (pressed & BTN_B) { hard_drop(p,player_no); return; }
    if (pad & BTN_DOWN) {
        if (!collision(p,p->x,p->y+1,p->rot)) { p->y++; p->score++; }
        else if (++p->lock_tick>8) lock_piece(p,player_no);
    } else {
        p->fall_tick++;
        if (p->fall_tick >= (unsigned char)(30-(p->level>25?25:p->level))) {
            p->fall_tick=0;
            if (!collision(p,p->x,p->y+1,p->rot)) { p->y++; p->lock_tick=0; }
            else if (++p->lock_tick>8) lock_piece(p,player_no);
        }
    }
}

/* Rendering: CHR tile 0 is blank; 0x80..0x87 are block colours. */
static void put(unsigned char x,unsigned char y,unsigned char tile) {
    vram_adr(NTADR_A(x,y)); vram_put(tile);
}
static void text(unsigned char x,unsigned char y,const char *s) {
    vram_adr(NTADR_A(x,y));
    while (*s) vram_put((unsigned char)*s++);
}
static void draw_piece(unsigned char bx,unsigned char by,unsigned char type,unsigned char rot,unsigned char tile) {
    unsigned char i;
    for (i=0;i<4;i++) put(bx+shapes[type][rot][i][0],by+shapes[type][rot][i][1],tile);
}
static void draw_board(Player *p,unsigned char left,unsigned char top) {
    unsigned char x,y,t;
    for (y=0;y<H;y++) for (x=0;x<W;x++) {
        t=p->grid[y][x];
        put(left+x,top+y,t?((t==GARBAGE)?0x87:(unsigned char)(0x80+t-1)):0);
    }
    /* Active piece and landing ghost are rendered as block tiles. */
    if (!p->over) {
        signed char gy=p->y;
        while (!collision(p,p->x,gy+1,p->rot)) gy++;
        for (x=0;x<4;x++) {
            signed char px=p->x+shapes[p->type][p->rot][x][0];
            signed char py=gy+shapes[p->type][p->rot][x][1];
            if (py>=0) put(left+px,top+py,0x87);
        }
        draw_piece(left+p->x,top+p->y,p->type,p->rot,(unsigned char)(0x80+p->type));
    }
}
static void draw_stats(Player *p,unsigned char x,unsigned char y) {
    /* compact fixed-width numeric fields */
    put(x,y,0); text(x,y,"SCORE");
    put(x,y+1,0); text(x,y+1,"LINES");
    put(x,y+2,0); text(x,y+2,"LEVEL");
}
static void draw_menu(void) {
    ppu_off(); vram_adr(NTADR_A(8,4)); vram_write("EVERBLOCKS DUO",14);
    text(10,10,menu_choice==0?"> 1 PLAYER":"  1 PLAYER");
    text(10,12,menu_choice==1?"> 2 PLAYER":"  2 PLAYER");
    text(10,14,"> SELECT: CHOOSE");
    text(7,20,"A: ROTATE  B: DROP");
    text(7,22,"SELECT: HOLD");
    ppu_on_all();
}
static void draw_game(void) {
    ppu_off();
    vram_adr(NTADR_A(0,0)); vram_fill(0,32*30);
    if (mode==MODE_SOLO) {
        text(12,1,"EVERBLOCKS");
        text(4,4,"HOLD"); text(24,4,"NEXT");
        draw_board(&p1,11,5);
        if (p1.held!=255) draw_piece(5,6,p1.held,0,(unsigned char)(0x80+p1.held));
        draw_piece(24,6,p1.next,0,(unsigned char)(0x80+p1.next));
        text(4,14,"SCORE"); text(4,16,"LINES"); text(4,18,"LEVEL");
    } else {
        text(12,1,"VERSUS");
        text(2,3,"P1"); text(19,3,"P2");
        draw_board(&p1,2,5); draw_board(&p2,19,5);
    }
    ppu_on_all();
}
static void begin_game(unsigned char versus) {
    init_player(&p1); init_player(&p2);
    mode=versus?MODE_VERSUS:MODE_SOLO;
    draw_game();
}

static const unsigned char palette_bg[]={0x0f,0x01,0x11,0x21, 0x0f,0x06,0x16,0x26, 0x0f,0x09,0x19,0x29, 0x0f,0x0c,0x1c,0x2c};
static const unsigned char palette_spr[]={0x0f,0x01,0x11,0x21, 0x0f,0x06,0x16,0x26, 0x0f,0x09,0x19,0x29, 0x0f,0x0c,0x1c,0x2c};

void main(void) {
    pal_bg(palette_bg);
    pal_spr(palette_spr);
    ppu_off();
    vram_adr(NTADR_A(0,0)); vram_fill(0,32*30);
    ppu_on_all();
    draw_menu();

    while (1) {
        ppu_wait_nmi();
        pad1=pad_poll(0); pad2=pad_poll(1);
        if (mode==MODE_MENU) {
            if ((pad1 & (BTN_UP|BTN_DOWN)) && !(old1 & (BTN_UP|BTN_DOWN))) menu_choice^=1;
            if (pad1 & BTN_START) begin_game(menu_choice);
            if (pad1 & BTN_A) begin_game(menu_choice);
            if (pad1 & BTN_SELECT) begin_game(menu_choice);
            old1=pad1;
            draw_menu();
        } else if (mode==MODE_SOLO || mode==MODE_VERSUS) {
            if ((pad1 & BTN_START) && !(old1 & BTN_START)) mode=MODE_PAUSE;
            else {
                update_player(&p1,pad1,old1,1);
                if (mode==MODE_VERSUS) update_player(&p2,pad2,old2,2);
                if (p1.over || (mode==MODE_VERSUS && p2.over)) {
                    winner=p1.over?2:1;
                    mode=MODE_GAMEOVER;
                }
                draw_game();
            }
            old1=pad1; old2=pad2;
        } else if (mode==MODE_PAUSE) {
            if ((pad1 & BTN_START) && !(old1 & BTN_START)) mode=MODE_SOLO;
            old1=pad1;
            ppu_off(); text(13,13,"PAUSED"); ppu_on_all();
        } else if (mode==MODE_GAMEOVER) {
            ppu_off();
            if (mode==MODE_GAMEOVER) {
                text(10,12,"GAME OVER");
                if (winner==1) text(10,14,"PLAYER 1 WINS");
                else if (winner==2 && p2.over==0) text(10,14,"PLAYER 2 WINS");
                else text(10,14,"PLAYER 2 WINS");
                text(7,20,"START TO MENU");
            }
            ppu_on_all();
            if ((pad1 & BTN_START) && !(old1 & BTN_START)) { mode=MODE_MENU; draw_menu(); }
            old1=pad1;
        }
    }
}
