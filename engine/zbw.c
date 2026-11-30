/*
 * zbw.c - Zangband as a world-generation library (headless).
 * Used natively for testing and compiled to WebAssembly for the 3D client.
 */
#include "angband.h"
#include "wild.h"

extern void player_wipe(void);

#ifdef __wasm__
#define EXPORT(name) __attribute__((export_name(#name)))
#else
#define EXPORT(name)
#endif

byte zb_hgt[WILD_SIZE][WILD_SIZE]; /* filled by create_terrain() (patched in wild1.c) */

static term zb_term;
static errr x_xtra(int n, int v) { (void)n; (void)v; return 0; }
static errr x_curs(int x, int y) { (void)x; (void)y; return 0; }
static errr x_wipe(int x, int y, int n) { (void)x; (void)y; (void)n; return 0; }
static errr x_text(int x, int y, int n, byte a, cptr s) { (void)x; (void)y; (void)n; (void)a; (void)s; return 0; }

/* ---------- output buffer ---------- */
static char *ob = NULL;
static int ob_len = 0, ob_cap = 0;

static void ob_reset(void) { ob_len = 0; if (ob) ob[0] = 0; }
static void ob_put(const char *s, int n)
{
	if (ob_len + n + 1 > ob_cap)
	{
		int nc = ob_cap ? ob_cap * 2 : 65536;
		while (nc < ob_len + n + 1) nc *= 2;
		ob = (char *)realloc(ob, nc);
		ob_cap = nc;
	}
	memcpy(ob + ob_len, s, n);
	ob_len += n;
	ob[ob_len] = 0;
}
static void ob_f(const char *fmt, ...)
{
	char tmp[1024];
	int n;
	va_list vp;
	va_start(vp, fmt);
	n = vsnprintf(tmp, sizeof(tmp), fmt, vp);
	va_end(vp);
	if (n > (int)sizeof(tmp) - 1) n = sizeof(tmp) - 1;
	ob_put(tmp, n);
}
static void ob_str(cptr s)
{
	ob_put("\"", 1);
	for (; *s; s++)
	{
		if (*s == '"' || *s == '\\') ob_put("\\", 1);
		if ((unsigned char)*s >= 32) ob_put(s, 1);
	}
	ob_put("\"", 1);
}

EXPORT(zb_buf) char *zb_buf(void) { return ob; }
EXPORT(zb_len) int zb_len(void) { return ob_len; }

/* ---------- dumps ---------- */
static void dump_monsters(int x0, int y0, int x1, int y1)
{
	int i, first = 1;
	ob_f(",\"monsters\":[");
	for (i = 1; i < m_max; i++)
	{
		monster_type *m_ptr = &m_list[i];
		monster_race *r_ptr;
		int b, dmg = 0;
		if (!m_ptr->r_idx) continue;
		if (m_ptr->fx < x0 || m_ptr->fy < y0 || m_ptr->fx >= x1 || m_ptr->fy >= y1) continue;
		r_ptr = &r_info[m_ptr->r_idx];
		for (b = 0; b < 4; b++)
			if (r_ptr->blow[b].method) dmg += r_ptr->blow[b].d_dice * (r_ptr->blow[b].d_side + 1) / 2;
		ob_f("%s{\"i\":%d,\"x\":%d,\"y\":%d,\"r\":%d,\"name\":", first ? "" : ",", i, m_ptr->fx, m_ptr->fy, m_ptr->r_idx);
		ob_str(r_name + r_ptr->name);
		ob_f(",\"ch\":%d,\"attr\":%d,\"lvl\":%d,\"hp\":%d,\"spd\":%d,\"dmg\":%d,\"ranged\":%d,\"friendly\":%d}",
		     (int)(unsigned char)r_ptr->d_char, r_ptr->d_attr, r_ptr->level, m_ptr->maxhp, r_ptr->speed, dmg,
		     (r_ptr->freq_spell || r_ptr->freq_inate) ? 1 : 0, is_pet(m_ptr) ? 1 : 0);
		first = 0;
	}
	ob_f("]");
}


/* ---------- objects, fields, time ---------- */
static void dump_obj(object_type *o_ptr, int idx, int x, int y, int price, int first)
{
	char buf[256];
	object_aware(o_ptr);
	object_known(o_ptr);
	object_desc(buf, o_ptr, TRUE, 3, 256);
	ob_f("%s{\"o\":%d,\"x\":%d,\"y\":%d,\"k\":%d,\"tval\":%d,\"sval\":%d,\"num\":%d,\"pval\":%d,\"dd\":%d,\"ds\":%d,\"toh\":%d,\"tod\":%d,\"ac\":%d,\"toa\":%d,\"wt\":%d,\"value\":%ld,\"price\":%d,\"name\":",
	     first ? "" : ",", idx, x, y, o_ptr->k_idx, o_ptr->tval, o_ptr->sval, o_ptr->number, o_ptr->pval,
	     o_ptr->dd, o_ptr->ds, o_ptr->to_h, o_ptr->to_d, o_ptr->ac, o_ptr->to_a, o_ptr->weight,
	     (long)object_value(o_ptr), price);
	ob_str(buf);
	ob_f("}");
}

static void dump_objects_fields(int x0, int y0, int x1, int y1)
{
	int x, y, first = 1;
	ob_f(",\"objects\":[");
	for (y = y0; y < y1; y++) for (x = x0; x < x1; x++)
	{
		s16b oi = area(x, y)->o_idx;
		while (oi)
		{
			object_type *o_ptr = &o_list[oi];
			if (o_ptr->k_idx) { dump_obj(o_ptr, oi, x, y, 0, first); first = 0; }
			oi = o_ptr->next_o_idx;
		}
	}
	ob_f("],\"fields\":[");
	first = 1;
	for (y = y0; y < y1; y++) for (x = x0; x < x1; x++)
	{
		s16b fi = area(x, y)->fld_idx;
		while (fi)
		{
			field_type *f_ptr = &fld_list[fi];
			if (f_ptr->t_idx)
			{
				ob_f("%s{\"f\":%d,\"x\":%d,\"y\":%d,\"t\":%d,\"type\":%d,\"info\":%d,\"name\":", first ? "" : ",",
				     fi, x, y, f_ptr->t_idx, t_info[f_ptr->t_idx].type, f_ptr->info);
				ob_str(t_info[f_ptr->t_idx].name ? t_info[f_ptr->t_idx].name : "");
				ob_f("}");
				first = 0;
			}
			fi = f_ptr->next_f_idx;
		}
	}
	ob_f("]");
}

void zb_ob_reset(void) { ob_reset(); }
void zb_ob_str(cptr s) { ob_str(s); }
void zb_ob_f(const char *fmt, ...)
{
	char tmp[1024];
	int n;
	va_list vp;
	va_start(vp, fmt);
	n = vsnprintf(tmp, sizeof(tmp), fmt, vp);
	va_end(vp);
	if (n > (int)sizeof(tmp) - 1) n = sizeof(tmp) - 1;
	ob_put(tmp, n);
}
void zb_dump_obj(object_type *o_ptr, int idx, int x, int y, int price, int first) { dump_obj(o_ptr, idx, x, y, price, first); }

/* Pick up (remove) a floor object */
EXPORT(zb_pick) int zb_pick(int oi)
{
	object_type *o_ptr;
	if (oi <= 0 || oi >= o_max) return 0;
	o_ptr = &o_list[oi];
	if (!o_ptr->k_idx) return 0;
	delete_dungeon_object(o_ptr);
	return 1;
}

/* Remove a field (e.g. a sprung or disarmed trap) */
EXPORT(zb_field_del) int zb_field_del(int fi)
{
	if (fi <= 0 || fi >= fld_max || !fld_list[fi].t_idx) return 0;
	delete_field_ptr(&fld_list[fi]);
	return 1;
}

/* Current turn and whether it is day on the surface */
EXPORT(zb_turn) long zb_turn(void) { return (long)turn; }
EXPORT(zb_is_day) int zb_is_day(void) { return ((turn % (10L * TOWN_DAWN)) < ((10L * TOWN_DAWN) / 2)) ? 1 : 0; }

/* Dump the currently accessible area: the wilderness cache or the dungeon level */
EXPORT(zb_dump) int zb_dump(void)
{
	int x, y;
	int x0 = p_ptr->min_wid, y0 = p_ptr->min_hgt, x1 = p_ptr->max_wid, y1 = p_ptr->max_hgt;
	static const char hx[] = "0123456789abcdef";

	ob_reset();
	ob_f("{\"depth\":%d,\"place\":%d,\"x0\":%d,\"y0\":%d,\"x1\":%d,\"y1\":%d,\"px\":%d,\"py\":%d,\"turn\":%ld,\"feat\":\"",
	     p_ptr->depth, p_ptr->place_num, x0, y0, x1, y1, p_ptr->px, p_ptr->py, (long)turn);
	for (y = y0; y < y1; y++)
	{
		for (x = x0; x < x1; x++)
		{
			byte f = area(x, y)->feat;
			char two[2];
			two[0] = hx[f >> 4];
			two[1] = hx[f & 15];
			ob_put(two, 2);
		}
	}
	ob_f("\"");
	if (!p_ptr->depth)
	{
		place_type *pl_ptr = &place[p_ptr->place_num];
		ob_f(",\"placename\":");
		ob_str(p_ptr->place_num ? pl_ptr->name : "");
		{
			/* block heights (+ town flag) around the view, one block of margin for interpolation */
			int bx0 = x0 / WILD_BLOCK_SIZE - 1, by0 = y0 / WILD_BLOCK_SIZE - 1;
			int bw = (x1 - x0) / WILD_BLOCK_SIZE + 2, bh = (y1 - y0) / WILD_BLOCK_SIZE + 2, bx, by;
			ob_f(",\"hgt\":{\"bx0\":%d,\"by0\":%d,\"bw\":%d,\"bh\":%d,\"sea\":%d,\"v\":[", bx0, by0, bw, bh, 256 / SEA_FRACTION);
			for (by = by0; by < by0 + bh; by++) for (bx = bx0; bx < bx0 + bw; bx++)
			{
				int cx = MAX(0, MIN(max_wild - 1, bx)), cy = MAX(0, MIN(max_wild - 1, by));
				ob_f("%s%d", (by == by0 && bx == bx0) ? "" : ",", zb_hgt[cy][cx]);
			}
			ob_f("],\"pl\":[");
			for (by = by0; by < by0 + bh; by++) for (bx = bx0; bx < bx0 + bw; bx++)
			{
				int cx = MAX(0, MIN(max_wild - 1, bx)), cy = MAX(0, MIN(max_wild - 1, by));
				ob_f("%s%d", (by == by0 && bx == bx0) ? "" : ",", wild[cy][cx].done.place);
			}
			ob_f("]}");
		}
	}
	dump_monsters(x0, y0, x1, y1);
	dump_objects_fields(x0, y0, x1, y1);
	ob_f(",\"day\":%d}", zb_is_day());
	return ob_len;
}

/* Feature table: name, glyph, flags */
EXPORT(zb_features) int zb_features(void)
{
	int i;
	ob_reset();
	ob_f("[");
	for (i = 0; i < z_info->f_max; i++)
	{
		feature_type *f_ptr = &f_info[i];
		ob_f("%s{\"name\":", i ? "," : "");
		ob_str(f_ptr->name ? f_name + f_ptr->name : "");
		ob_f(",\"ch\":%d,\"attr\":%d,\"flags\":%d}", (int)(unsigned char)f_ptr->d_char, f_ptr->d_attr, f_ptr->flags);
	}
	ob_f("]");
	return ob_len;
}

/* ---------- actions ---------- */
EXPORT(zb_move) int zb_move(int x, int y)
{
	int ox = p_ptr->min_wid, oy = p_ptr->min_hgt;
	if (p_ptr->depth)
	{
		p_ptr->px = x;
		p_ptr->py = y;
		return 0;
	}
	p_ptr->wilderness_x = x;
	p_ptr->wilderness_y = y;
	p_ptr->px = x;
	p_ptr->py = y;
	move_wild();
	return (ox != p_ptr->min_wid || oy != p_ptr->min_hgt) ? 1 : 0;
}

EXPORT(zb_kill) void zb_kill(int i)
{
	if (i > 0 && i < m_max && m_list[i].r_idx)
	{
		(void)monster_death(i, FALSE);
		delete_monster_idx(i);
	}
}

/* Freeze every monster: in our world Zangband only spawns, the 3D client acts */
EXPORT(zb_feat_at) int zb_feat_at(int x, int y)
{
	return area(x, y)->feat;
}

static void new_level(void)
{
	change_level(p_ptr->depth);
	generate_cave();
}

EXPORT(zb_down) int zb_down(int x, int y)
{
	zb_move(x, y);
	if (area(x, y)->feat != FEAT_MORE) return 0;
	p_ptr->state.create_up_stair = TRUE;
	move_dun_level(1);
	turn += 100;
	new_level();
	return 1;
}

EXPORT(zb_up) int zb_up(int x, int y)
{
	zb_move(x, y);
	if (area(x, y)->feat != FEAT_LESS) return 0;
	p_ptr->state.create_down_stair = TRUE;
	move_dun_level(-1);
	turn += 100;
	new_level();
	return 1;
}

/* Fall through a trap door */
EXPORT(zb_fall) int zb_fall(int x, int y)
{
	zb_move(x, y);
	if (!p_ptr->depth) return 0;
	move_dun_level(1);
	turn += 100;
	new_level();
	return 1;
}

/* Word of Recall: dungeon -> surface, town -> deepest visited level of the local dungeon */
EXPORT(zb_recall) int zb_recall(int x, int y)
{
	zb_move(x, y);
	if (p_ptr->depth)
	{
		p_ptr->depth = 0;
	}
	else
	{
		dun_type *d_ptr = place[p_ptr->place_num].dungeon;
		if (!p_ptr->place_num || !d_ptr) return 0;
		p_ptr->depth = MAX(d_ptr->recall_depth, d_ptr->min_level);
	}
	turn += 100;
	new_level();
	return 1;
}

/* Summon monsters next to (x,y) the Zangband way; returns how many appeared */
EXPORT(zb_summon) int zb_summon(int x, int y)
{
	int before = m_cnt;
	p_ptr->px = x; p_ptr->py = y;
	(void)summon_specific(0, x, y, MAX(p_ptr->depth, 1), 0, TRUE, FALSE, FALSE);
	return m_cnt - before;
}

/* Advance game time (affects day/night on the surface) */
EXPORT(zb_turns) long zb_turns(int n)
{
	turn += n;
	return (long)turn;
}

EXPORT(zb_init) int zb_init(unsigned int seed)
{
	static char lp[1024] = "lib/";

	init_file_paths(lp);

	term_init(&zb_term, 80, 24, 256);
	zb_term.xtra_hook = x_xtra;
	zb_term.curs_hook = x_curs;
	zb_term.wipe_hook = x_wipe;
	zb_term.text_hook = x_text;
	angband_term[0] = &zb_term;
	Term_activate(&zb_term);

	init_angband();
	if (init_w_info()) return -1;
	if (init_t_info()) return -2;

	Rand_quick = FALSE;
	Rand_state_init(seed);

	wipe_all_list();
	player_wipe();
	vanilla_town = FALSE;
	p_ptr->lev = 1;
	p_ptr->max_lev = 1;
	turn = (10L * TOWN_DAWN) / 4 + 1;

	{ int i; for (i = 0; i < A_MAX; i++) { p_ptr->stat[i].cur = p_ptr->stat[i].max = 150; p_ptr->stat[i].ind = 15; } }
	p_ptr->rp.psex = 0; p_ptr->rp.prace = 0; p_ptr->rp.pclass = 0;
	sp_ptr = &sex_info[0]; rp_ptr = &race_info[0]; cp_ptr = &class_info[0]; mp_ptr = &magic_info[0];
	p_ptr->au = 0;
	seed_flavor = randint0(0x10000000);
	flavor_init();

	create_wilderness();
	character_dungeon = TRUE;
	change_level(0);
	p_ptr->px = p_ptr->wilderness_x;
	p_ptr->py = p_ptr->wilderness_y;
	move_wild();
	return 0;
}

#ifndef __wasm__
extern int zb_store_open(int x, int y);
extern int zb_store_buy(int oi);
int main(int argc, char *argv[])
{
	FILE *f;
	if (zb_init(argc > 1 ? atoi(argv[1]) : 42)) { printf("init failed\n"); return 1; }
	zb_dump();
	f = fopen("/tmp/zb_town.json", "w"); fputs(ob, f); fclose(f);
	printf("town dump %d bytes\n", ob_len);
	if (argc > 3) { int ok = zb_store_open(atoi(argv[2]), atoi(argv[3])); printf("store open %d\n%s\n", ok, ob ? ob : ""); }
	return 0;
}
#endif
