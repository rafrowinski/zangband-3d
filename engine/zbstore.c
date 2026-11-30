/*
 * zbstore.c - shop access for the 3D client.
 * Includes store.c directly so it can reuse its static state (st_ptr, f_ptr)
 * and functions (store_maint, price_item, allocate_store). Build this INSTEAD of store.c.
 */
#include "store.c"

#ifdef __wasm__
#define ZEXPORT(name) __attribute__((export_name(#name)))
#else
#define ZEXPORT(name)
#endif

/* output helpers live in zbw.c */
extern void zb_ob_reset(void);
extern void zb_ob_f(const char *fmt, ...);
extern void zb_ob_str(cptr s);
extern void zb_dump_obj(object_type *o_ptr, int idx, int x, int y, int price, int first);

static field_type *zb_find_build(int x, int y)
{
	s16b fi = area(x, y)->fld_idx;
	while (fi)
	{
		field_type *fp = &fld_list[fi];
		if (fp->t_idx && t_info[fp->t_idx].type == FTYPE_BUILD) return fp;
		fi = fp->next_f_idx;
	}
	return NULL;
}

static void zb_store_list(void)
{
	s16b oi;
	int first = 1;
	zb_ob_reset();
	zb_ob_f("{\"name\":");
	zb_ob_str(t_info[f_ptr->t_idx].name ? t_info[f_ptr->t_idx].name : "?");
	zb_ob_f(",\"type\":%d,\"home\":%d,\"items\":[", st_ptr->type, st_ptr->type == BUILD_STORE_HOME ? 1 : 0);
	oi = st_ptr->stock;
	while (oi)
	{
		object_type *o_ptr = &o_list[oi];
		if (o_ptr->k_idx)
		{
			zb_dump_obj(o_ptr, oi, 0, 0, (int)price_item(o_ptr, FALSE), first);
			first = 0;
		}
		oi = o_ptr->next_o_idx;
	}
	zb_ob_f("]}");
}

/* Open the shop whose entrance field is at (x,y). Returns 1 and fills the buffer. */
ZEXPORT(zb_store_open) int zb_store_open(int x, int y)
{
	int maintain_num, i;
	field_type *fp = zb_find_build(x, y);
	if (!fp) return 0;

	p_ptr->px = x;
	p_ptr->py = y;
	f_ptr = fp;
	st_ptr = get_current_store();
	if (!st_ptr) return 0;

	field_script_const(fp, FIELD_ACT_SB_INIT, "");

	maintain_num = (turn - st_ptr->last_visit) / (10L * STORE_TURNS);
	st_ptr->max_stock = (fp->data[7] & ST_HALF_INVEN) ? STORE_INVEN_MAX / 2 : STORE_INVEN_MAX;
	if (allocate_store(st_ptr)) maintain_num++;
	if (maintain_num > 20) maintain_num = 20;
	if (maintain_num)
	{
		for (i = 0; i < maintain_num; i++) store_maint();
		st_ptr->last_visit = turn;
	}
	zb_store_list();
	return 1;
}

ZEXPORT(zb_store_list) int zb_store_list_x(void) { if (!st_ptr || !f_ptr) return 0; zb_store_list(); return 1; }

/* Buy (remove) one item of the stack o_idx from the open shop. Fills the buffer with the shop list. */
ZEXPORT(zb_store_buy) int zb_store_buy(int oi)
{
	s16b cur;
	if (!st_ptr) return 0;
	cur = st_ptr->stock;
	while (cur)
	{
		object_type *o_ptr = &o_list[cur];
		if (cur == oi)
		{
			object_type tmp;
			COPY(&tmp, o_ptr, object_type);
			tmp.number = 1;
			zb_ob_reset();
			zb_dump_obj(&tmp, 0, 0, 0, (int)price_item(o_ptr, FALSE), 1);
			if (o_ptr->number > 1) o_ptr->number--;
			else delete_held_object(&st_ptr->stock, o_ptr);
			return 1;
		}
		cur = o_ptr->next_o_idx;
	}
	return 0;
}
