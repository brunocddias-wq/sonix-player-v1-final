// Appearance presets share the same live setters as the individual editors.
// No background task, artwork copy or duplicate player is kept here.
#include "profiles.h"
#include "appearance.h"
#include "settings.h"
#include "screensaver.h"
#include "src/system/device/power.h"
#include "src/gui/fonts/fonts.h"
#include "src/gui/nowplaying/player.h"
#include "src/gui/shell/glassbg.h"
#include "src/gui/shell/home_style.h"
#include "src/gui/shell/manual.h"
#include "src/gui/shell/iconset.h"
#include "src/gui/shell/main_menu.h"
#include "src/gui/shell/quickpanel.h"
#include "src/gui/shell/settingsrow.h"
#include "src/gui/shell/switcher.h"
#include "src/gui/shell/theme.h"
#include "src/gui/shell/toast.h"
#include "src/system/core/lang.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { STYLE, PALETTE, ACCENT, RGB, TINT, ART, DIM, BORDERLESS, ICONS, SCALE, HIDE,
	SIZE, PLAYER, COVER, SAVER, SOURCE, FRAME, VIZ, EFFECT, FULL, ARROW, BOTH, RAIL, PAIR,
	// 1.9.5 facets (0 = follow the theme). Slots saved by 1.9.4 stop at PAIR and
	// read the four as 0, so no saved profile is lost.
	LAYOUT, CARDS, ICONFAM, WALL, N };
enum { LEGACY_N = PAIR + 1 };
static const int maximum[N] = {7,6,THEME_ACCENT_COUNT,0xffffff,1,1,90,1,1,110,31,
	2,7,1,1,2,1,1,2,1,1,1,2,2,2,3,2,2};
typedef struct {
	int v[N];
	char order[7], face[128], icons[128], paper[128], file[128];
} look_t;
static const char *const names[] = {"Orbit", "Prisma", "Studio", "Mono", "Slate", "Pearl"};
enum { PROFILE_COUNT = 7, PREVIOUS = PROFILE_COUNT, ORIGINAL };
static const char *profile_name(int index) {
	return index == 6 ? tr("profiles_graphite") : names[index];
}
static const char *const slots[] = {"look1","look2","look3","look4","look5","look6","look7","look_previous","look_original"};
static const char *const tiles[] = {"music","streaming","audiobooks","connections","more","settings"};
static gui_config_t *config;
static lv_obj_t *individual, *chooser, *detail, *preview, *picks[14], *sizes[2], *reset_row, *actions[6], *visibility[6], *up[6];
static lv_obj_t *active_label, *apply_label, *undo_row, *original_row, *save_row;
static int choice;
static const char *const classics[] = {
	"appearance_dark","appearance_light","appearance_tokyo_night","appearance_amber_short",
	"appearance_oled","appearance_liquid_glass","appearance_custom"
};
static const char *look_name(int id) {
	return id<PROFILE_COUNT ? profile_name(id) : tr(classics[id-PROFILE_COUNT]);
}
static lv_obj_t *edit_hint;

static look_t current(void) {
	look_t a = {.v = {home_style(),theme_get_kind(),theme_get_accent()+1,
		(int)(lv_color_to_u32(theme_get_custom_accent()) & 0xffffff),theme_dynamic_tint(),
		glassbg_artwork_enabled(),glassbg_dim_percent(),theme_glass_borders_hidden(),
		main_menu_icons_only(),main_menu_icon_scale(),home_hidden(),fonts_text_size(),
		player_layout_get(),player_cover_tint_get(),screensaver_get_enabled(),screensaver_source(),
		screensaver_style(),screensaver_get_visualizer(),screensaver_visualizer_style(),
		screensaver_get_visualizer_fullscreen(),screensaver_get_show_chevron(),
		quickpanel_both_sliders(),quickpanel_level_target(),quickpanel_level_pair(),
		ui_layout_mode(),ui_card_shape(),ui_icon_mode(),ui_wallpaper_mode()}};
	strcpy(a.order, home_order(config_get("ui","home_order","")));
	snprintf(a.face,sizeof a.face,"%s",fonts_choice());
	snprintf(a.icons,sizeof a.icons,"%s",iconset_active_name());
	snprintf(a.paper,sizeof a.paper,"%s",glassbg_current_name());
	snprintf(a.file,sizeof a.file,"%s",theme_custom_file());
	return a;
}

static look_t preset(int i) {
	static const int palettes[] = {THEME_KIND_LIQUID_GLASS,THEME_KIND_LIQUID_GLASS,THEME_KIND_AMBER_ON_BLACK,THEME_KIND_OLED,THEME_KIND_DARK,THEME_KIND_TOKYO_NIGHT,THEME_KIND_DARK};
	static const int players[] = {PLAYER_LAYOUT_IMMERSIVE,PLAYER_LAYOUT_VINYL,PLAYER_LAYOUT_STUDIO,PLAYER_LAYOUT_POSTER,PLAYER_LAYOUT_STANDARD,PLAYER_LAYOUT_ALTERNATIVE,PLAYER_LAYOUT_STANDARD};
	look_t a = {.v = {[STYLE]=i+1,[PALETTE]=palettes[i],[ACCENT]=1,[TINT]=i==1,
		[ART]=i==1,[DIM]=70,[BORDERLESS]=i==1,[ICONS]=i==3 && !main_menu_large(),[SCALE]=i==3?75:100,
		[PLAYER]=players[i],[COVER]=i==1,[SAVER]=1,[FRAME]=i==0,[VIZ]=i==1||i==2,
		[EFFECT]=i==2?SCREENSAVER_VIZ_STYLE_LED:SCREENSAVER_VIZ_STYLE_NEON,[ARROW]=i!=3,
		[BOTH]=i==1,[RAIL]=i==2?QP_LEVEL_VOLUME:QP_LEVEL_BRIGHTNESS},
		.face="default",.order="012345"};
	if (i==6) { a.v[ACCENT]=0; a.v[RGB]=0xe6e6e6; }
	if (i==5) {
		a.v[ACCENT]=0;
		a.v[RGB]=0x86d9df;
		a.v[FRAME]=1;
		a.v[BOTH]=1;
		strcpy(a.order,"012435");
	}
	if (i==1) strcpy(a.order,"014325");
	if (i==2) strcpy(a.order,"031245");
	if (i==3) strcpy(a.order,"014235");
	return a;
}

// One bounded record plus the original resource names per slot.
static bool store(int index, const look_t *a) {
	const char *s = slots[index];
	char buf[192];
	size_t n = 0;
	for (int j=0;j<N;j++) {
		int len=snprintf(buf+n,sizeof buf-n,"%d,",a->v[j]);
		if (len<0 || (size_t)len>=sizeof buf-n) return false;
		n+=len;
	}
	config_set(s,"order",a->order);
	config_set(s,"face",a->face);
	config_set(s,"icons",a->icons);
	config_set(s,"paper",a->paper);
	config_set(s,"file",a->file);
	config_set(s,"v1",buf);
	return !strcmp(config_get(s,"v1",""),buf);
}

static bool read_slot(int index, look_t *a) {
	const char *s=slots[index], *p=config_get(s,"v1","");
	for (int j=0;j<N;j++) {
		if (!*p && j>=LEGACY_N) { a->v[j]=0; continue; }
		char *end;
		long v=strtol(p,&end,10);
		if (end==p || *end!=',' || v<0 || v>maximum[j]) return false;
		a->v[j]=(int)v;
		p=end+1;
	}
	if (*p || a->v[SCALE]<60) return false;
	strcpy(a->order,home_order(config_get(s,"order","")));
	char *to[]={a->face,a->icons,a->paper,a->file};
	const char *keys[]={"face","icons","paper","file"};
	for (int j=0;j<4;j++) {
		const char *v=config_get(s,keys[j],"");
		if (strpbrk(v,"/\\") || !strcmp(v,"..")) return false;
		snprintf(to[j],128,"%s",v);
	}
	return true;
}

static bool install(const look_t *a) {
	const int *v=a->v;
	bool ok=true;
	theme_begin_update();
	config_set_int("ui","layout_mode",v[LAYOUT]);
	config_set_int("ui","card_shape",v[CARDS]);
	config_set_int("ui","icon_mode",v[ICONFAM]);
	config_set_int("ui","wallpaper_mode",v[WALL]);
	config_set_int("ui","home_style",v[STYLE]);
	config_set("ui","home_order",a->order);
	config_set_int("ui","home_hidden",v[HIDE]);
	config_set_bool("ui","main_menu_icons_only",v[ICONS]);
	config_set_int("ui","main_menu_icon_scale",v[SCALE]);
	config_set("ui","glass_wallpaper",a->paper);
	config_set_int("ui","glass_wallpaper_dim",v[DIM]);
	glassbg_set_artwork(v[ART]);
	glassbg_init();
	if (strcmp(a->icons,iconset_active_name())) {
		if (iconset_select(a->icons)) config_set("ui","icon_set",a->icons);
		else ok=false;
	}
	if (strcmp(a->face,fonts_choice())) {
		if (fonts_set_face(a->face)) config_set("ui","font",a->face);
		else ok=false;
	}
	if (v[SIZE]!=fonts_text_size()) {
		if (fonts_set_text_size(v[SIZE])) config_set_int("ui","text_size",v[SIZE]);
		else ok=false;
	}
	if (v[PALETTE]==THEME_KIND_CUSTOM && !theme_select_custom_file(a->file)) ok=false;
	else theme_set_kind(v[PALETTE]);
	if (!v[ACCENT]) theme_set_custom_accent(lv_color_hex(v[RGB]));
	else theme_set_accent(v[ACCENT]-1);
	theme_set_dynamic_tint(v[TINT]);
	theme_set_glass_borders_hidden(v[BORDERLESS]);
	glassbg_sync();
	player_cover_tint_set(v[COVER]);
	player_layout_set(v[PLAYER]);
	screensaver_set_source(v[SOURCE]);
	screensaver_set_style(v[FRAME]);
	screensaver_set_visualizer_style(v[EFFECT]);
	screensaver_set_visualizer_fullscreen(v[FULL]);
	screensaver_set_visualizer(v[VIZ]);
	screensaver_set_show_chevron(v[ARROW]);
	screensaver_set_enabled(v[SAVER]);
	quickpanel_set_level_target(v[RAIL]);
	quickpanel_set_level_pair(v[PAIR]);
	quickpanel_set_both_sliders(v[BOTH]);
	theme_repaint();
	theme_end_update();
	appearance_sync_profile();
	return ok;
}

static lv_obj_t *mini[6], *strip, *description, *subtitle;
static const char *const layouts[] = {"musicsettings_layout_standard","musicsettings_layout_alternative",
	"musicsettings_layout_studio","musicsettings_layout_immersive","musicsettings_layout_poster",
	"musicsettings_layout_aam","musicsettings_layout_vinyl","musicsettings_layout_sticker"};

static int active_look(void) {
	int id=home_style()-1;
	if (id>=0) {
		look_t saved;
		if (!read_slot(id,&saved)) saved=preset(id);
		if (saved.v[PALETTE]==(int)theme_get_kind()) return id;
	}
	return PROFILE_COUNT+(int)theme_get_kind();
}

static bool resolve(int id, look_t *out) {
	if (id>=PROFILE_COUNT) {
		// Leave individual settings (including the independent menu density)
		// intact. Clear the profile overlay even for Graphite -> Dark.
		*out=current();
		out->v[STYLE]=0;
		out->v[PALETTE]=id-PROFILE_COUNT;
		// Choosing a theme means its own defaults: the facets go back to
		// "follow the theme" (Undo brings them back with the rest).
		out->v[LAYOUT]=out->v[CARDS]=out->v[ICONFAM]=out->v[WALL]=0;
		return false;
	}
	if (read_slot(id,out)) return true;
	*out=preset(id);
	return false;
}
static void paint(void) {
	int active=active_look();
	lv_label_set_text_fmt(active_label,"%s  ·  %s",tr("looks_active"),look_name(active));
	for (int i=0;i<14;i++) {
		lv_obj_t *l=lv_obj_get_child(picks[i],0);
		lv_label_set_text_fmt(l,"%s%s",i==active?">  ":"",look_name(i));
		lv_obj_set_style_bg_color(picks[i],i==active?theme()->accent:theme_now_playing_fill(),0);
		lv_obj_set_style_text_color(l,i==active?theme_on_accent():theme()->text_primary,0);
	}
	for (int i=0;i<2;i++) settingsrow_pill_active(sizes[i],main_menu_large()==(i==0));
	lv_obj_set_hidden(edit_hint,home_style()!=0);
	look_t a;
	bool saved=resolve(choice,&a);
	lv_obj_set_hidden(reset_row,!saved);
	static const unsigned bg[]={0x15181e,0xf5f5f5,0x181b30,0x17120b,0x000000,0x1b304b,0x242630};
	static const unsigned ink[]={0x68bdff,0x1e72a9,0x9aa5ff,0xffb946,0xffffff,0x7ae0df,0xcbb7fc};
	int style=a.v[STYLE], theme_id=a.v[PALETTE];
	lv_color_t accent=!a.v[ACCENT]?lv_color_hex(a.v[RGB]):a.v[ACCENT]==1?
		lv_color_hex(ink[theme_id]):theme_accent_preset(a.v[ACCENT]-1);
	lv_obj_set_style_bg_color(preview,lv_color_hex(bg[theme_id]),0);
	bool top=style==1||style==4||style==6;
	bool full=style==7 || (!style && (theme_id==THEME_KIND_DARK || theme_id==THEME_KIND_LIGHT || theme_id==THEME_KIND_CUSTOM));
	lv_obj_set_hidden(strip,full);
	lv_obj_set_pos(strip,4,top?4:59);
	lv_obj_set_style_bg_color(strip,accent,0);
	int cols=home_is_list(style)?1:style==4?3:2, w=48/cols, h=(full?63:54)/(6/cols);
	int slot=0;
	for (int i=0;i<6;i++) {
		int id=a.order[i]-'0';
		bool hidden=(a.v[HIDE]>>id)&1;
		lv_obj_set_hidden(mini[id],hidden);
		if (hidden) continue;
		int row=slot/cols,col=slot%cols;
		int delta=0;
		lv_obj_set_pos(mini[id],4+col*w+(col?delta:0),(top?14:4)+row*h);
		lv_obj_set_size(mini[id],w-2+(col?-delta:delta),h-2);
		lv_obj_set_style_radius(mini[id],home_is_list(style)?1:5,0);
		lv_obj_set_style_bg_color(mini[id],lv_color_mix(accent,lv_color_hex(bg[theme_id]),180-id*18),0);
		slot++;
	}
	lv_label_set_text(description,look_name(choice));
	lv_label_set_text(subtitle,tr(choice>=PROFILE_COUNT?"appearance_theme":saved?"profiles_saved":layouts[a.v[PLAYER]]));
	lv_obj_set_style_bg_color(lv_obj_get_parent(apply_label),theme()->accent,0);
	lv_obj_set_style_text_color(apply_label,theme_on_accent(),0);
	for (int i=0;i<6;i++) {
		lv_obj_set_style_bg_color(up[i],theme_now_playing_fill(),0);
		lv_obj_set_style_bg_color(visibility[i],theme_now_playing_fill(),0);
	}
	lv_label_set_text(apply_label,tr("profiles_apply"));
	lv_obj_set_hidden(undo_row,!read_slot(PREVIOUS,&a));
	lv_obj_set_hidden(original_row,!read_slot(ORIGINAL,&a));
	lv_obj_set_hidden(save_row,!home_style());
	const char *order=home_order(config_get("ui","home_order",""));
	for (int j=0;j<6;j++) {
		int id=order[j]-'0';
		lv_obj_set_hidden(lv_obj_get_parent(actions[j]),!home_style());
		lv_label_set_text(actions[j],tr(tiles[id]));
		lv_obj_set_hidden(visibility[j],id==5);
		lv_label_set_text(lv_obj_get_child(visibility[j],0),tr((home_hidden()>>id)&1?"profiles_show":"profiles_hide"));
		lv_obj_set_hidden(up[j],j==0);
	}
}

static void select_cb(lv_event_t *e) {
	if (switcher_back_drag_active()) return;
	choice=(int)(intptr_t)lv_event_get_user_data(e);
	paint();
	switch_screen(detail);
}

static void apply_cb(lv_event_t *e) {
	int slot=(int)(intptr_t)lv_event_get_user_data(e);
	if (switcher_back_drag_active()) return;
	bool selecting=slot<0;
	look_t next, old=current();
	if (selecting) {
		if (!home_style() && choice==active_look() && choice>=PROFILE_COUNT) { back_btn_cb(NULL); return; }
		resolve(choice,&next);
	} else if (!read_slot(slot,&next)) return;
	if (selecting && choice==PROFILE_COUNT+THEME_KIND_CUSTOM && !theme_reload_custom()) {
		toast_error("appearance_custom_invalid");
		return;
	}
	config_batch_begin();
	bool ok=config_get("look_original","v1",NULL) || store(ORIGINAL,&old);
	if (ok && store(PREVIOUS,&old)) ok=install(&next);
	else ok=false;
	bool written=config_batch_end();
	choice=active_look();
	if (selecting && written && ok) {
		back_btn_cb(NULL);
		lv_obj_scroll_to_y(lv_obj_get_parent(undo_row),0,LV_ANIM_OFF);
	}
	paint();
	toast_plain(!written || !ok?"profiles_failed":"profiles_done");
}

static void save_cb(lv_event_t *e) {
	(void)e;
	int slot=home_style()-1;
	if (slot<0) return;
	look_t a=current();
	bool ok=store(slot,&a) && config_save();
	choice=slot;
	paint();
	toast_plain(ok?"profiles_saved":"profiles_failed");
}

static void reset_cb(lv_event_t *e) {
	(void)e;
	if (choice>=PROFILE_COUNT) return;
	config_set(slots[choice],"v1","");
	if (!config_save()) toast_error("profiles_failed");
	paint();
}

static void edit_cb(lv_event_t *e) {
	int k=(int)(intptr_t)lv_event_get_user_data(e), j=k%6;
	char order[7];
	strcpy(order,home_order(config_get("ui","home_order","")));
	int id=order[j]-'0';
	if (!home_style()) return;
	if (k>=6 && j>0) {
		order[j]=order[j-1];
		order[j-1]='0'+id;
		config_set("ui","home_order",order);
	} else if (id!=5) config_set_int("ui","home_hidden",home_hidden()^(1u<<id));
	if (!config_save()) toast_error("profiles_failed");
	theme_repaint();
	paint();
}

static void saver_cb(lv_event_t *e) {
	(void)e;
	if (screensaver_get_enabled()) { power_notify_activity(); screensaver_show(); }
	else switch_screen(settings_display_screen());
}

static lv_obj_t *box(lv_obj_t *parent,int w,int h) {
	lv_obj_t *o=lv_obj_create(parent);
	lv_obj_remove_style_all(o);
	lv_obj_set_scrollable(o,false);
	lv_obj_set_clickable(o,false);
	lv_obj_set_size(o,w,h);
	return o;
}

static lv_obj_t *label(lv_obj_t *parent,const char *text,int w,int x,int y) {
	lv_obj_t *l=lv_label_create(parent);
	lv_obj_add_style(l,&theme_style_text,0);
	lv_obj_set_style_text_font(l,&font_ui_16,0);
	lv_obj_set_width(l,w);
	lv_label_set_long_mode(l,LV_LABEL_LONG_DOT);
	lv_label_set_text(l,text);
	lv_obj_set_pos(l,x,y);
	return l;
}

static lv_obj_t *button(lv_obj_t *parent,int w,int x,const char *name,lv_event_cb_t cb,int arg) {
	lv_obj_t *b=lv_button_create(parent);
	lv_obj_remove_style_all(b);
	lv_obj_add_style(b,&theme_style_card,0);
	lv_obj_set_style_pad_all(b,0,0);
	lv_obj_set_style_radius(b,12,0);
	lv_obj_set_style_bg_grad_dir(b,LV_GRAD_DIR_NONE,0);
	lv_obj_set_style_bg_opa(b,LV_OPA_COVER,0);
	lv_obj_set_style_bg_color(b,theme_now_playing_fill(),0);
	lv_obj_set_style_bg_color(b,theme()->accent,LV_STATE_PRESSED);
	lv_obj_set_size(b,w,39);
	lv_obj_set_x(b,x);
	lv_obj_t *l=label(b,name,lv_pct(100),0,0);
	lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_CENTER,0);
	lv_obj_center(l);
	lv_obj_add_event_cb(b,cb,LV_EVENT_CLICKED,(void *)(intptr_t)arg);
	return b;
}

static void size_cb(lv_event_t *e) {
	if (switcher_back_drag_active()) return;
	main_menu_set_large((intptr_t)lv_event_get_user_data(e)==0);
	paint();
}

static lv_obj_t *page(const char *key, lv_obj_t **screen) {
	*screen=lv_obj_create(NULL);
	switcher_attach_back_gesture(*screen);
	lv_obj_t *body=settingsrow_page(*screen,config,key);
	settingsrow_title_corner_slots(settingsrow_page_title(*screen),config,0);
	lv_obj_set_style_pad_row(body,5,0);
	return body;
}

static void loaded(lv_event_t *e) {
	(void)e;
	if (chooser) { paint(); return; }
	int width=config->screen_width-2*config->padding;
	lv_obj_t *hub=settingsrow_page(appearance_screen,config,"appearance");
	manual_attach_help(appearance_screen,settingsrow_page_title(appearance_screen),config,"personalize",0,0);
	lv_obj_set_style_pad_row(hub,8,0);
	lv_obj_t *options=page("appearance",&chooser);
	lv_obj_t *size_screen;
	lv_obj_t *size_body=page("home_menu_size",&size_screen);
	lv_obj_t *list=page("profiles_preview",&detail);
	lv_obj_t *targets[]={chooser,size_screen,lv_obj_get_screen(individual)};
	const char *titles[]={"looks_choose","home_menu_size","looks_advanced"};
	for (int i=0;i<3;i++) {
		lv_obj_t *row=settingsrow_add(hub,titles[i],NULL,switch_screen_cb,targets[i]);
		lv_obj_set_height(row,68);
		settingsrow_name_lines(row,2);
	}
	for (int i=0;i<2;i++) {
		sizes[i]=button(size_body,width,0,tr(i?"home_menu_compact":"home_menu_large"),size_cb,i);
		lv_obj_set_height(sizes[i],64);
	}
	choice=active_look();
	active_label=label(options,"",width,0,0);
	lv_obj_set_style_text_align(active_label,LV_TEXT_ALIGN_CENTER,0);
	undo_row=settingsrow_action(options,"profiles_undo",apply_cb,(void *)PREVIOUS);
	static const unsigned colors[]={0x8db8e0,0x52baff,0xf4af36,0xffffff,0x87959a,0x4c9faa,0x646464,
		0x343434,0xf5f5f5,0x819beb,0xffb946,0x000000,0x6984ae,0xb99ddf};
	for (int j=0;j<14;j++) {
		int id=(j+7)%14;
		lv_obj_t *row=button(options,width,0,look_name(id),select_cb,id);
		picks[id]=row;
		lv_obj_set_height(row,47);
		lv_obj_t *l=lv_obj_get_child(row,0);
		lv_obj_set_width(l,width-52);
		lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_LEFT,0);
		lv_obj_align(l,LV_ALIGN_LEFT_MID,42,0);
		lv_obj_t *swatch=box(row,24,24);
		lv_obj_align(swatch,LV_ALIGN_LEFT_MID,10,0);
		lv_obj_set_style_bg_color(swatch,lv_color_hex(colors[id]),0);
		lv_obj_set_style_bg_opa(swatch,LV_OPA_COVER,0);
		lv_obj_set_style_radius(swatch,7,0);
		lv_obj_set_style_border_color(swatch,lv_color_hex(0x999999),0);
		lv_obj_set_style_border_width(swatch,1,0);
	}
	lv_obj_t *card=box(list,width,70);
	preview=box(card,54,70);
	lv_obj_set_style_radius(preview,8,0);
	lv_obj_set_style_bg_opa(preview,LV_OPA_COVER,0);
	for (int j=0;j<6;j++) {
		mini[j]=box(preview,1,1);
		lv_obj_set_style_bg_opa(mini[j],LV_OPA_COVER,0);
	}
	strip=box(preview,46,7);
	lv_obj_set_style_bg_opa(strip,LV_OPA_COVER,0);
	lv_obj_set_style_radius(strip,3,0);
	description=label(card,"",width-66,66,10);
	lv_obj_set_style_text_font(description,&font_ui_16,0);
	subtitle=label(card,"",width-66,66,38);
	lv_obj_set_style_text_font(subtitle,&font_ui_14,0);
	lv_obj_t *b=button(list,width,0,"",apply_cb,-1);
	apply_label=lv_obj_get_child(b,0);
	lv_obj_add_style(b,&theme_style_accent_bg,0);
	lv_obj_set_style_text_color(apply_label,theme_on_accent(),0);
	lv_obj_set_height(b,52);
	button(list,width,0,tr("cancel"),back_btn_cb,0);
	reset_row=settingsrow_action(list,"profiles_reset",reset_cb,NULL);
	appearance_section(individual,"profiles_tab");
	save_row=settingsrow_action(individual,"profiles_save",save_cb,NULL);
	original_row=settingsrow_action(individual,"profiles_original",apply_cb,(void *)ORIGINAL);
	settingsrow_name_lines(original_row,2);
	lv_obj_set_height(original_row,62);
	settingsrow_add(individual,"screensaver",NULL,switch_screen_cb,settings_display_screen());
	settingsrow_action(individual,"profiles_test",saver_cb,NULL);
	appearance_section(individual,"profiles_icons");
	edit_hint=label(individual,tr("profiles_hint"),width,0,0);
	lv_label_set_long_mode(edit_hint,LV_LABEL_LONG_WRAP);
	for (int i=0;i<6;i++) {
		lv_obj_t *row=box(individual,width,40);
		actions[i]=label(row,"",width-124,0,9);
		visibility[i]=button(row,76,width-120,"",edit_cb,i);
		up[i]=button(row,40,width-40,"↑",edit_cb,i+6);
	}
	paint();
}

static void attach(lv_obj_t *container) {
	individual=container;
	switcher_attach_back_gesture(lv_obj_get_screen(container));
	lv_obj_add_event_cb(appearance_screen,loaded,LV_EVENT_SCREEN_LOAD_START,NULL);
}

void profiles_init(gui_config_t *cfg) {
	config=cfg;
	appearance_profiles_entry(attach);
}
