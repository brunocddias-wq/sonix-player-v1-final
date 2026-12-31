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
	SIZE, PLAYER, COVER, SAVER, SOURCE, FRAME, VIZ, EFFECT, FULL, ARROW, BOTH, RAIL, PAIR, N };
static const int maximum[N] = {7,6,THEME_ACCENT_COUNT,0xffffff,1,1,90,1,1,110,31,
	2,7,1,1,2,1,1,2,1,1,1,2,2};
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
static const char *const tiles[] = {"music","streaming","audiobooks","dac","more","settings"};
static gui_config_t *config;
static lv_obj_t *individual, *tabs[2], *list, *preview, *picks[7], *actions[6], *visibility[6], *up[6];
static lv_obj_t *apply_label, *undo_row, *original_row, *save_row;
static int choice;
static bool adjusting;
static lv_obj_t *edit_hint;

static look_t current(void) {
	look_t a = {.v = {home_style(),theme_get_kind(),theme_get_accent()+1,
		(int)(lv_color_to_u32(theme_get_custom_accent()) & 0xffffff),theme_dynamic_tint(),
		glassbg_artwork_enabled(),glassbg_dim_percent(),theme_glass_borders_hidden(),
		main_menu_icons_only(),main_menu_icon_scale(),home_hidden(),fonts_text_size(),
		player_layout_get(),player_cover_tint_get(),screensaver_get_enabled(),screensaver_source(),
		screensaver_style(),screensaver_get_visualizer(),screensaver_visualizer_style(),
		screensaver_get_visualizer_fullscreen(),screensaver_get_show_chevron(),
		quickpanel_both_sliders(),quickpanel_level_target(),quickpanel_level_pair()}};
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
	char buf[128];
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
	appearance_sync_profile();
	return ok;
}

static lv_obj_t *mini[6], *strip, *description, *subtitle;
static const char *const layouts[] = {"musicsettings_layout_standard","musicsettings_layout_alternative",
	"musicsettings_layout_studio","musicsettings_layout_immersive","musicsettings_layout_poster",
	"musicsettings_layout_aam","musicsettings_layout_vinyl","musicsettings_layout_sticker"};

static void paint(void) {
	for (int i=0;i<2;i++) {
		bool selected = i == (int)adjusting;
		lv_obj_set_style_bg_color(tabs[i],selected?theme()->accent:theme_now_playing_fill(),0);
		lv_obj_set_style_text_color(lv_obj_get_child(tabs[i],0),selected?theme_on_accent():theme()->text_primary,0);
	}
	lv_obj_set_hidden(edit_hint,home_style()!=0);
	look_t a;
	bool saved=read_slot(choice,&a);
	if (!saved) a=preset(choice);
	for (int i=0;i<PROFILE_COUNT;i++) {
		lv_obj_set_style_bg_color(picks[i],i==choice?theme()->accent:theme_now_playing_fill(),0);
		lv_obj_set_style_text_color(lv_obj_get_child(picks[i],0),i==choice?theme_on_accent():theme()->text_primary,0);
	}
	static const unsigned bg[]={0x15181e,0xf5f5f5,0x181b30,0x17120b,0x000000,0x1b304b,0x242630};
	static const unsigned ink[]={0x68bdff,0x1e72a9,0x9aa5ff,0xffb946,0xffffff,0x7ae0df,0xcbb7fc};
	int style=a.v[STYLE], theme_id=a.v[PALETTE];
	lv_color_t accent=!a.v[ACCENT]?lv_color_hex(a.v[RGB]):a.v[ACCENT]==1?
		lv_color_hex(ink[theme_id]):theme_accent_preset(a.v[ACCENT]-1);
	lv_obj_set_style_bg_color(preview,lv_color_hex(bg[theme_id]),0);
	bool top=style==1||style==4||style==6;
	lv_obj_set_hidden(strip,style==7);
	lv_obj_set_pos(strip,4,top?4:59);
	lv_obj_set_style_bg_color(strip,accent,0);
	int cols=home_is_list(style)?1:style==4?3:2, w=48/cols, h=(style==7?63:54)/(6/cols);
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
	lv_label_set_text(description,tr(layouts[a.v[PLAYER]]));
	lv_label_set_text(subtitle,tr(saved?"profiles_saved":"profiles_factory"));
	lv_obj_set_style_bg_color(lv_obj_get_parent(apply_label),theme()->accent,0);
	lv_obj_set_style_text_color(apply_label,theme_on_accent(),0);
	for (int i=0;i<6;i++) {
		lv_obj_set_style_bg_color(up[i],theme_now_playing_fill(),0);
		lv_obj_set_style_bg_color(visibility[i],theme_now_playing_fill(),0);
	}
	lv_label_set_text_fmt(apply_label,"%s  ·  %s",tr("profiles_apply"),profile_name(choice));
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
	choice=(int)(intptr_t)lv_event_get_user_data(e);
	paint();
}

static void apply_cb(lv_event_t *e) {
	int slot=(int)(intptr_t)lv_event_get_user_data(e);
	if (slot<0) slot=choice;
	look_t next, old=current();
	if (!read_slot(slot,&next)) {
		if (slot>=PROFILE_COUNT) return;
		next=preset(slot);
	}
	config_batch_begin();
	bool ok=config_get("look_original","v1",NULL) || store(ORIGINAL,&old);
	if (ok && store(PREVIOUS,&old)) ok=install(&next);
	else ok=false;
	bool written=config_batch_end();
	if (home_style()) choice=home_style()-1;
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

static void tab_cb(lv_event_t *e) {
	if (switcher_back_drag_active()) return;
	adjusting=lv_event_get_user_data(e)!=NULL;
	lv_obj_set_hidden(list,adjusting);
	lv_obj_set_hidden(individual,!adjusting);
	paint();
}

// Create the extra controls only when Appearance is first visited.
static void loaded(lv_event_t *e) {
	(void)e;
	if (list) { paint(); return; }
	const int width=config->screen_width-2*config->padding;
	const int top=settingsrow_content_top(config);
	const int body=top+43;
	lv_obj_set_y(individual,body);
	lv_obj_set_height(individual,config->screen_height-body);
	lv_obj_set_hidden(individual,true);
	list=settingsrow_body(appearance_screen,config,body);
	lv_obj_set_style_pad_top(list,3,0);
	lv_obj_set_style_pad_row(list,4,0);
	lv_obj_t *bar=box(appearance_screen,width,39);
	lv_obj_set_pos(bar,config->padding,top);
	tabs[0]=button(bar,width/2-2,0,tr("profiles_tab"),tab_cb,0);
	tabs[1]=button(bar,width/2-2,width/2+2,tr("profiles_adjust"),tab_cb,1);
	choice=home_style()?home_style()-1:0;
	for (int r=0;r<2;r++) {
		lv_obj_t *row=box(list,width,39);
		int count=r?3:4, step=(width+4)/count;
		for (int j=0;j<count;j++) {
			int id=r*4+j;
			picks[id]=button(row,step-4,j*step,profile_name(id),select_cb,id);
			if (!r) lv_obj_set_style_text_font(lv_obj_get_child(picks[id],0),&font_ui_14,0);
		}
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
	lv_obj_t *h=label(card,tr("profiles_preview"),width-66,66,1);
	lv_obj_set_style_text_font(h,&font_ui_14,0);
	description=label(card,"",width-66,66,21);
	lv_obj_set_style_text_font(description,&font_ui_20_bold,0);
	subtitle=label(card,"",width-66,66,49);
	lv_obj_set_style_text_font(subtitle,&font_ui_14,0);
	lv_obj_t *b=button(list,width,0,"",apply_cb,-1);
	apply_label=lv_obj_get_child(b,0);
	lv_obj_add_style(b,&theme_style_accent_bg,0);
	lv_obj_set_style_text_color(apply_label,theme_on_accent(),0);
	undo_row=settingsrow_action(list,"profiles_undo",apply_cb,(void *)PREVIOUS);
	save_row=settingsrow_action(list,"profiles_save",save_cb,NULL);
	settingsrow_add(individual,"screensaver",NULL,switch_screen_cb,settings_display_screen());
	settingsrow_action(individual,"profiles_test",saver_cb,NULL);
	label(list,tr("profiles_icons"),width,0,0);
	edit_hint=label(list,tr("profiles_hint"),width,0,0);
	lv_label_set_long_mode(edit_hint,LV_LABEL_LONG_WRAP);
	for (int i=0;i<6;i++) {
		lv_obj_t *row=box(list,width,40);
		actions[i]=label(row,"",width-124,0,9);
		visibility[i]=button(row,76,width-120,"",edit_cb,i);
		up[i]=button(row,40,width-40,"↑",edit_cb,i+6);
	}
	original_row=settingsrow_action(list,"profiles_original",apply_cb,(void *)ORIGINAL);
	settingsrow_action(list,"profiles_reset",reset_cb,NULL);
	paint();
}

static void attach(lv_obj_t *container) {
	individual=container;
	lv_obj_add_event_cb(appearance_screen,loaded,LV_EVENT_SCREEN_LOAD_START,NULL);
}

void profiles_init(gui_config_t *cfg) {
	config=cfg;
	appearance_profiles_entry(attach);
}
