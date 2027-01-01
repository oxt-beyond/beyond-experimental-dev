/* Copyright (C) 2003-2015 LiveCode Ltd.

This file is part of LiveCode.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

/* Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
   (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
   Seth Morrow (2026); its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "oxtstring.h"
#include "oxtbuild.h"

const uint1 OXTisotranslations[256] =
    {
		  0,   1,   2,   3,   4,   5,   6,   7,   8,   9,  10,  11,  12,  13, 173, 176,
		178, 179, 182, 183, 184, 185, 186, 189, 195, 197,  26, 198, 215, 218, 222, 223,
		 32,  33,  34,  35,  36,  37,  38,  39,  40,  41,  42,  43,  44,  45,  46,  47,
		 48,  49,  50,  51,  52,  53,  54,  55,  56,  57,  58,  59,  60,  61,  62,  63,
		 64,  65,  66,  67,  68,  69,  70,  71,  72,  73,  74,  75,  76,  77,  78,  79,
		 80,  81,  82,  83,  84,  85,  86,  87,  88,  89,  90,  91,  92,  93,  94,  95,
		 96,  97,  98,  99, 100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111,
		112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 122, 123, 124, 125, 126, 127,
		240, 245, 226, 196, 227, 201, 160, 224, 246, 228,   1, 220, 206, 249, 250, 251,
		253, 212, 213, 210, 211, 165, 208, 209, 247, 170,   2, 221, 207, 254, 255, 217,
		202, 193, 162, 163, 219, 180,   3, 164, 172, 169, 187, 199, 194,   4, 168, 248,
		161, 177,   5,   6, 171, 181, 166, 225, 252,   7, 188, 200,  11,  12,  14, 192,
		203, 231, 229, 204, 128, 129, 174, 130, 233, 131, 230, 232, 237, 234, 235, 236,
         15, 132, 241, 238, 239, 205, 133,  16, 175, 244, 242, 243, 134,  17,  18, 167,
		136, 135, 137, 139, 138, 140, 190, 141, 143, 142, 144, 145, 147, 146, 148, 149,
		 19, 150, 152, 151, 153, 155, 154, 214, 191, 157, 156, 158, 159,  20,  21, 216
    };

const uint1 OXTmactranslations[256] =
    {
          0, 138, 154, 166, 173, 178, 179, 185,   8,   9,  10, 188, 189,  13, 190, 208,
		215, 221, 222, 240, 253, 254,  22,  23,  24,  25,  26,  27,  28,  29,  30,  31,
		 32,  33,  34,  35,  36,  37,  38,  39,  40,  41,  42,  43,  44,  45,  46,  47,
		 48,  49,  50,  51,  52,  53,  54,  55,  56,  57,  58,  59,  60,  61,  62,  63,
		 64,  65,  66,  67,  68,  69,  70,  71,  72,  73,  74,  75,  76,  77,  78,  79,
		 80,  81,  82,  83,  84,  85,  86,  87,  88,  89,  90,  91,  92,  93,  94,  95,
		 96,  97,  98,  99, 100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111,
		112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 122, 123, 124, 125, 126, 127,
		196, 197, 199, 201, 209, 214, 220, 225, 224, 226, 228, 227, 229, 231, 233, 232,
		234, 235, 237, 236, 238, 239, 241, 243, 242, 244, 246, 245, 250, 249, 251, 252,
		134, 176, 162, 163, 167, 149, 182, 223, 174, 169, 153, 180, 168,  14, 198, 216,
		 15, 177,  16,  17, 165, 181,  18,  19,  20,  21,  22, 170, 186,  23, 230, 248,
		191, 161, 172,  24, 131,  25,  27, 171, 187, 133, 160, 192, 195, 213, 140, 156,
		150, 151, 147, 148, 145, 146, 247,  28, 255, 159,  29, 164, 139, 155,  30,  31,
		135, 183, 130, 132, 137, 194, 202, 193, 203, 200, 205, 206, 207, 204, 211, 212,
		128, 210, 218, 219, 217, 129, 136, 152, 175, 141, 142, 143, 184, 144, 157, 158
    };


const char * const OXTtoolnames[] =
    {
        "undefined", "browse", "brush", "bucket",
        "button", "curve", "dropper", "eraser",
        "field", "graphic", "help", "image", "lasso",
        "line", "oval", "pencil", "pointer",
        "polygon", "rectangle", "regular polygon",
        "rounded rectangle", "scrollbar", "player", "browser",
        "select", "spray", "text"
    };

const uint4 OXTbuildnumber = OXT_BUILD_REVISION;

const char * const OXTcopystring = "Copy of ";
const char * const OXTstandardstring = "standard";
const char * const OXTdialogstring = "dialog";
const char * const OXTmovablestring = "movable";
const char * const OXTpalettestring = "palette";
const char * const OXTmodalstring = "modal";
const char * const OXTsheetstring = "sheet";
const char * const OXTdrawerstring = "drawer";
const char * const OXTmodelessstring = "modeless";
const char * const OXTtoplevelstring = "toplevel";
const char * const OXTtransparentstring = "transparent";
const char * const OXTopaquestring = "opaque";
const char * const OXTrectanglestring = "rectangle";
const char * const OXTshadowstring = "shadow";
const char * const OXTscrollingstring = "scrolling";
const char * const OXTroundrectstring = "roundrect";
const char * const OXTcheckboxstring = "checkbox";
const char * const OXTradiobuttonstring = "radiobutton";
const char * const OXTlinestring = "line";
const char * const OXTpolygonstring = "polygon";
const char * const OXTarcstring = "arc";
const char * const OXTovalstring = "oval";
const char * const OXTregularstring = "regular";
const char * const OXTcurvestring = "curve";
const char * const OXTtextstring = "text";
const char * const OXTleftstring = "left";
const char * const OXTcenterstring = "center";
const char * const OXTrightstring = "right";
const char * const OXTjustifystring = "justify";
const char * const OXTplainstring = "plain";
const char * const OXTmixedstring = "mixed";
const char * const OXTboxstring = "box";
const char * const OXTthreedboxstring = "threedbox";
const char * const OXTunderlinestring = "underline";
const char * const OXTstrikeoutstring = "strikeout";
const char * const OXTgroupstring = "group";
const char * const OXTlinkstring = "link";
const char * const OXTtruestring = "true";
const char * const OXTfalsestring = "false";
const char * const OXTdownstring = "down";
const char * const OXTupstring = "up";
const char * const OXTshiftstring = "shift";
const char * const OXTcommandstring = "command";
const char * const OXTcontrolstring = "control";
const char * const OXTmod1string = "alt";
const char * const OXTpulldownstring = "pulldown";
const char * const OXTpopupstring = "popup";
const char * const OXToptionstring = "option";
const char * const OXTcascadestring = "cascade";
const char * const OXTcombostring = "combobox";
const char * const OXTtabstring = "tabbed";
const char * const OXTstackstring = "stack";
const char * const OXTaudiostring = "audioclip";
const char * const OXTvideostring = "videoclip";
const char * const OXTdefaultstring = "default";
const char * const OXTtitlestring = "title";
const char * const OXTmenustring = "menu";
const char * const OXTminimizestring = "minimize";
const char * const OXTmaximizestring = "maximize";
const char * const OXTclosestring = "close";
const char * const OXTmetalstring = "metal";
const char * const OXTutilitystring = "system";
const char * const OXTnoshadowstring = "noshadow";
const char * const OXTbackgroundstring = "background";
const char * const OXTforcetaskbarstring = "forcetaskbar";
const char * const OXTunicodestring = "unicode";
const char * const OXTnativestring = "native";

const char * const OXTcardstring = "card";
const char * const OXTbuttonstring = "button";
const char * const OXTgraphicstring = "graphic";
const char * const OXTepsstring = "EPS";
const char * const OXTscrollbarstring = "scrollbar";
const char * const OXTplayerstring = "player";
const char * const OXTscalestring = "scale";
const char * const OXTprogressstring = "progress";
const char * const OXTimagestring = "image";
const char * const OXTfieldstring = "field";
const char * const OXTcolorstring = "colorPalette";
const char * const OXTmagnifierstring = "magnifier";
const char * const OXTwidgetstring = "widget";

const char * const OXTnotfoundstring = "not found";
const char * const OXTplatformstring = PLATFORM_STRING;
const char * const OXTlnfamstring = "Appearance Manager";
const char * const OXTlnfmacstring = "Macintosh";
const char * const OXTlnfmotifstring = "Motif";
const char * const OXTlnfwinstring = "Windows 95";
const char * const OXTuntitledstring = "Untitled";
// MW-2012-08-29: [[ Bug 10309 ]] Update 'applicationstring' to be 'LiveCode'.
const char * const OXTapplicationstring = "livecode";
const char * const OXTanswernamestring = "Answer Dialog";
const char * const OXTasknamestring = "Ask Dialog";
const char * const OXTfsnamestring = "File Selector";
const char * const OXTcsnamestring = "Color Chooser";
const char * const OXThelpnamestring = "Help";
const char * const OXThomenamestring = "Home";
const char * const OXThcstatnamestring = "HyperCard Import Status";
const char * const OXTmessagenamestring = "Message Box";
const char * const OXTdonestring = "done";
const char * const OXTnullstring = "";
const char * const OXTintersectstring = "intersect";
const char * const OXTsurroundstring = "surround";
const char * const OXTtopstring = "top";
const char * const OXTbottomstring = "bottom";
const char * const OXTcancelstring = "Cancel";

const char * const OXTtextalignstrings[] = { OXTleftstring, OXTcenterstring, OXTrightstring, OXTjustifystring };

OXTNameRef OXTN_msg;
OXTNameRef OXTN_each;
OXTNameRef OXTN_it;

OXTNameRef OXTN_cancel;

OXTNameRef OXTN_default_text_font;
OXTNameRef OXTN_platform_string;
OXTNameRef OXTN_version_string;

OXTNameRef OXTN_metadata;
OXTNameRef OXTN_runs;
OXTNameRef OXTN_style;

OXTNameRef OXTN_down;
OXTNameRef OXTN_up;

OXTNameRef OXTN_empty;
OXTNameRef OXTN_files;
OXTNameRef OXTN_image;
OXTNameRef OXTN_objects;
OXTNameRef OXTN_private;
OXTNameRef OXTN_text;
OXTNameRef OXTN_styles;
OXTNameRef OXTN_styledtext;
OXTNameRef OXTN_rtftext;
OXTNameRef OXTN_htmltext;
OXTNameRef OXTN_png;
OXTNameRef OXTN_gif;
OXTNameRef OXTN_jpeg;
OXTNameRef OXTN_rtf;
OXTNameRef OXTN_html;
OXTNameRef OXTN_win_bitmap;
OXTNameRef OXTN_win_metafile;
OXTNameRef OXTN_win_enh_metafile;

OXTNameRef OXTN_browser;
OXTNameRef OXTN_command_line;
OXTNameRef OXTN_development;
OXTNameRef OXTN_development_cmdline;
OXTNameRef OXTN_helper_application;
OXTNameRef OXTN_installer;
OXTNameRef OXTN_installer_cmdline;
OXTNameRef OXTN_mobile;
OXTNameRef OXTN_player;
OXTNameRef OXTN_server;
OXTNameRef OXTN_standalone_application;

OXTNameRef OXTN_all;
OXTNameRef OXTN_auto_key;
OXTNameRef OXTN_disk;
OXTNameRef OXTN_activate;
OXTNameRef OXTN_high_level;
OXTNameRef OXTN_system;

OXTNameRef OXTN_ansi;
OXTNameRef OXTN_arabic;
OXTNameRef OXTN_bulgarian;
OXTNameRef OXTN_chinese;
OXTNameRef OXTN_english;
OXTNameRef OXTN_greek;
OXTNameRef OXTN_hebrew;
OXTNameRef OXTN_japanese;
OXTNameRef OXTN_korean;
OXTNameRef OXTN_lithuanian;
OXTNameRef OXTN_polish;
OXTNameRef OXTN_roman;
OXTNameRef OXTN_russian;
OXTNameRef OXTN_simple_chinese;
OXTNameRef OXTN_thai;
OXTNameRef OXTN_turkish;
OXTNameRef OXTN_ukrainian;
OXTNameRef OXTN_unicode;
OXTNameRef OXTN_utf8;
OXTNameRef OXTN_vietnamese;
OXTNameRef OXTN_w_char;
OXTNameRef OXTN_asterisk_char;

OXTNameRef OXTN_plain;
OXTNameRef OXTN_bold;
OXTNameRef OXTN_italic;
OXTNameRef OXTN_bold_italic;

OXTNameRef OXTN_unknown;
OXTNameRef OXTN_x86;
OXTNameRef OXTN_x86_64;
OXTNameRef OXTN_motorola_powerpc;
OXTNameRef OXTN_i386;
OXTNameRef OXTN_arm;
OXTNameRef OXTN_arm64;

OXTNameRef OXTN_local_mac;
OXTNameRef OXTN_local_win32;
OXTNameRef OXTN_android;
OXTNameRef OXTN_iphone;
OXTNameRef OXTN_wince;

OXTNameRef OXTN_mac_os;
OXTNameRef OXTN_win32;

OXTNameRef OXTN_done;

OXTNameRef OXTN_staticgray;
OXTNameRef OXTN_grayscale;
OXTNameRef OXTN_staticcolor;
OXTNameRef OXTN_pseudocolor;
OXTNameRef OXTN_truecolor;
OXTNameRef OXTN_directcolor;

OXTNameRef OXTN_bounds;
OXTNameRef OXTN_pixels;
OXTNameRef OXTN_opaque_pixels;

OXTNameRef OXTN_desktop;
OXTNameRef OXTN_documents;
OXTNameRef OXTN_engine;
OXTNameRef OXTN_fonts;
OXTNameRef OXTN_resources;
OXTNameRef OXTN_home;
OXTNameRef OXTN_start;
OXTNameRef OXTN_temporary;
OXTNameRef OXTN_support;

OXTNameRef OXTN_apple;
OXTNameRef OXTN_control;
OXTNameRef OXTN_extension;
OXTNameRef OXTN_preferences;

OXTNameRef OXTN_unhandled;
OXTNameRef OXTN_handled;
OXTNameRef OXTN_passed;

OXTNameRef OXTN_page_setup_dialog;
OXTNameRef OXTN_pagesetup;
OXTNameRef OXTN_print_dialog;
OXTNameRef OXTN_printer;
OXTNameRef OXTN_color_chooser;
OXTNameRef OXTN_color;
OXTNameRef OXTN_file_selector;
OXTNameRef OXTN_file;
OXTNameRef OXTN_folder;
OXTNameRef OXTN_folders;
OXTNameRef OXTN_answer_dialog;
OXTNameRef OXTN_ask_dialog;

OXTNameRef OXTN_clear;
OXTNameRef OXTN_effect;
OXTNameRef OXTN_error;
OXTNameRef OXTN_information;
OXTNameRef OXTN_password;
OXTNameRef OXTN_program;
OXTNameRef OXTN_question;
OXTNameRef OXTN_record;
OXTNameRef OXTN_titled;
OXTNameRef OXTN_warning;

OXTNameRef OXTN_messagename;
OXTNameRef OXTM_msgchanged;
OXTNameRef OXTN_hcstat;
OXTNameRef OXTM_apple_event;
OXTNameRef OXTM_arrow_key;
OXTNameRef OXTM_assert_error;
OXTNameRef OXTM_backspace_key;
OXTNameRef OXTM_close_background;
OXTNameRef OXTM_close_card;
OXTNameRef OXTM_close_control;
OXTNameRef OXTM_close_field;
OXTNameRef OXTM_close_stack;
OXTNameRef OXTM_close_stack_request;
OXTNameRef OXTM_color_changed;
OXTNameRef OXTM_command_key_down;
OXTNameRef OXTM_control_key_down;
OXTNameRef OXTM_copy_key;
OXTNameRef OXTM_current_time_changed;
OXTNameRef OXTM_cut_key;
OXTNameRef OXTM_debug_str;

OXTNameRef OXTM_delete_audioclip;
OXTNameRef OXTM_delete_background;
OXTNameRef OXTM_delete_button;
OXTNameRef OXTM_delete_card;
OXTNameRef OXTM_delete_eps;
OXTNameRef OXTM_delete_field;
OXTNameRef OXTM_delete_graphic;
OXTNameRef OXTM_delete_group;
OXTNameRef OXTM_delete_image;
OXTNameRef OXTM_delete_key;
OXTNameRef OXTM_delete_scrollbar;
OXTNameRef OXTM_delete_player;
OXTNameRef OXTM_delete_stack;
OXTNameRef OXTM_delete_videoclip;
OXTNameRef OXTM_delete_widget;
OXTNameRef OXTM_delete_url;
OXTNameRef OXTM_desktop_changed;
OXTNameRef OXTM_drag_drop;
OXTNameRef OXTM_drag_end;
OXTNameRef OXTM_drag_enter;
OXTNameRef OXTM_drag_leave;
OXTNameRef OXTM_drag_move;
OXTNameRef OXTM_drag_start;
OXTNameRef OXTM_edit_script;
OXTNameRef OXTM_enter_in_field;
OXTNameRef OXTM_enter_key;
OXTNameRef OXTM_error_dialog;
OXTNameRef OXTM_escape_key;
OXTNameRef OXTM_eval;
OXTNameRef OXTM_exit_field;
OXTNameRef OXTM_focus_in;
OXTNameRef OXTM_focus_out;
OXTNameRef OXTM_function_key;
OXTNameRef OXTM_get_cached_urls;
OXTNameRef OXTM_get_url;
OXTNameRef OXTM_get_url_status;
OXTNameRef OXTM_gradient_edit_ended;
OXTNameRef OXTM_gradient_edit_started;
OXTNameRef OXTM_help;
OXTNameRef OXTM_hot_spot_clicked;
OXTNameRef OXTM_icon_menu_pick;
OXTNameRef OXTM_icon_menu_opening;
OXTNameRef OXTM_status_icon_menu_pick;
OXTNameRef OXTM_status_icon_menu_opening;
OXTNameRef OXTM_status_icon_click;
OXTNameRef OXTM_status_icon_double_click;
OXTNameRef OXTM_iconify_stack;
OXTNameRef OXTM_id_changed;
OXTNameRef OXTM_idle;
OXTNameRef OXTM_internal;
OXTNameRef OXTM_internal2;
OXTNameRef OXTM_internal3;
OXTNameRef OXTM_key_down;
OXTNameRef OXTM_key_up;
OXTNameRef OXTM_keyboard_activated;
OXTNameRef OXTM_keyboard_deactivated;
OXTNameRef OXTM_library_stack;
OXTNameRef OXTM_link_clicked;
OXTNameRef OXTM_load_url;
OXTNameRef OXTM_main_stack_changed;
OXTNameRef OXTM_main_stacks_changed;

OXTNameRef OXTM_menu_pick;
OXTNameRef OXTM_message;
OXTNameRef OXTM_message_handled;
OXTNameRef OXTM_message_not_handled;
OXTNameRef OXTM_mouse_double_down;
OXTNameRef OXTM_mouse_double_up;
OXTNameRef OXTM_mouse_down;
OXTNameRef OXTM_mouse_down_in_backdrop;
OXTNameRef OXTM_mouse_enter;
OXTNameRef OXTM_mouse_leave;
OXTNameRef OXTM_mouse_move;
OXTNameRef OXTM_mouse_release;
OXTNameRef OXTM_mouse_still_down;
OXTNameRef OXTM_mouse_up;
OXTNameRef OXTM_mouse_up_in_backdrop;
OXTNameRef OXTM_mouse_within;
OXTNameRef OXTM_move_control;
OXTNameRef OXTM_move_stack;
OXTNameRef OXTM_move_stopped;
OXTNameRef OXTM_movie_touched;
OXTNameRef OXTM_name_changed;
OXTNameRef OXTM_new_audioclip;
OXTNameRef OXTM_new_background;
OXTNameRef OXTM_new_card;
OXTNameRef OXTM_new_stack;
OXTNameRef OXTM_new_tool;
OXTNameRef OXTM_new_videoclip;
OXTNameRef OXTM_node_changed;
OXTNameRef OXTM_object_selection_ended;
OXTNameRef OXTM_object_selection_started;
OXTNameRef OXTM_open_background;
OXTNameRef OXTM_open_card;
OXTNameRef OXTM_open_control;
OXTNameRef OXTM_open_field;
OXTNameRef OXTM_open_stack;
OXTNameRef OXTM_option_key_down;
OXTNameRef OXTM_paste_key;
OXTNameRef OXTM_play_paused;
OXTNameRef OXTM_play_rate_changed;
OXTNameRef OXTM_play_started;
OXTNameRef OXTM_play_stopped;
OXTNameRef OXTM_post_url;
OXTNameRef OXTM_preopen_background;
OXTNameRef OXTM_preopen_card;
OXTNameRef OXTM_preopen_control;
OXTNameRef OXTM_preopen_stack;
OXTNameRef OXTM_property_changed;
OXTNameRef OXTM_put_url;
OXTNameRef OXTM_qtdebugstr;
OXTNameRef OXTM_raw_key_down;
OXTNameRef OXTM_raw_key_up;
OXTNameRef OXTM_relaunch;
OXTNameRef OXTM_release_stack;
OXTNameRef OXTM_reload_stack;
OXTNameRef OXTM_resize_control;
OXTNameRef OXTM_resize_control_ended;
OXTNameRef OXTM_resize_control_started;
OXTNameRef OXTM_resize_stack;
OXTNameRef OXTM_resolution_error;
OXTNameRef OXTM_resume;
OXTNameRef OXTM_resume_stack;
OXTNameRef OXTM_return_in_field;
OXTNameRef OXTM_return_key;
OXTNameRef OXTM_save_stack_request;
OXTNameRef OXTM_script_error;
OXTNameRef OXTM_script_execution_error;
OXTNameRef OXTM_scrollbar_beginning;
OXTNameRef OXTM_scrollbar_drag;
OXTNameRef OXTM_scrollbar_end;
OXTNameRef OXTM_scrollbar_line_dec;
OXTNameRef OXTM_scrollbar_line_inc;
OXTNameRef OXTM_scrollbar_page_dec;
OXTNameRef OXTM_scrollbar_page_inc;
OXTNameRef OXTM_selected_object_changed;
OXTNameRef OXTM_selection_changed;
OXTNameRef OXTM_signal;
OXTNameRef OXTM_shell;
OXTNameRef OXTM_shut_down;
OXTNameRef OXTM_shut_down_request;
OXTNameRef OXTM_socket_error;
OXTNameRef OXTM_socket_closed;
OXTNameRef OXTM_socket_timeout;
OXTNameRef OXTM_start_up;
OXTNameRef OXTM_suspend;
OXTNameRef OXTM_suspend_stack;
OXTNameRef OXTM_tab_key;
OXTNameRef OXTM_text_changed;
OXTNameRef OXTM_trace;
OXTNameRef OXTM_trace_break;
OXTNameRef OXTM_trace_done;
OXTNameRef OXTM_trace_error;
OXTNameRef OXTM_undo_changed;
OXTNameRef OXTM_undo_key;
OXTNameRef OXTM_uniconify_stack;
OXTNameRef OXTM_unload_url;
OXTNameRef OXTM_update_screen;
OXTNameRef OXTM_update_var;

#ifdef FEATURE_PLATFORM_URL
OXTNameRef OXTM_url_progress;
#endif


OXTNameRef OXTN_font_default;
OXTNameRef OXTN_font_usertext;
OXTNameRef OXTN_font_menutext;
OXTNameRef OXTN_font_content;
OXTNameRef OXTN_font_message;
OXTNameRef OXTN_font_tooltip;
OXTNameRef OXTN_font_system;

OXTNameRef OXTM_system_appearance_changed;

const struct { const char *cstring; OXTNameRef *name_var; } kInitialNames[] =
{
	{ "msg", &OXTN_msg },
	{ "each", &OXTN_each },
	{ "it", &OXTN_it },
	
	{ "Cancel", &OXTN_cancel },

	{ DEFAULT_TEXT_FONT, &OXTN_default_text_font },
	{ PLATFORM_STRING, &OXTN_platform_string },
	{ OXT_BUILD_ENGINE_SHORT_VERSION, &OXTN_version_string },

	{ "metadata", &OXTN_metadata },
	{ "runs", &OXTN_runs },
	{ "style", &OXTN_style },

	{ "down", &OXTN_down },
	{ "up", &OXTN_up },

	{ "empty", &OXTN_empty },
	{ "files", &OXTN_files },
	{ "image", &OXTN_image },
	{ "objects", &OXTN_objects },
	{ "private", &OXTN_private },
	{ "text", &OXTN_text },
	{ "styles", &OXTN_styles },
    { "styledtext", &OXTN_styledtext },
    { "rtftext", &OXTN_rtftext },
    { "htmltext", &OXTN_htmltext },
    { "png", &OXTN_png },
    { "gif", &OXTN_gif },
    { "jpeg", &OXTN_jpeg },
	{ "windows bitmap", &OXTN_win_bitmap },
	{ "windows metafile", &OXTN_win_metafile },
	{ "windows enhanced metafile", &OXTN_win_enh_metafile },
	{ "rtf", &OXTN_rtf },
	{ "html", &OXTN_html },

	{ "browser", &OXTN_browser },
	{ "command line", &OXTN_command_line },
	{ "development", &OXTN_development },
    { "development command line", &OXTN_development_cmdline },
	{ "helper application", &OXTN_helper_application },
	{ "installer", &OXTN_installer },
    { "installer command line", &OXTN_installer_cmdline },
	{ "mobile", &OXTN_mobile },
	{ "player", &OXTN_player },
	{ "server", &OXTN_server },
	{ "standalone application", &OXTN_standalone_application },

	{ "all", &OXTN_all },
	{ "autokey", &OXTN_auto_key },
	{ "disk", &OXTN_disk },
	{ "activate", &OXTN_activate },
	{ "highlevel", &OXTN_high_level },
	{ "system", &OXTN_system },

	{ "ansi", &OXTN_ansi },
	{ "arabic", &OXTN_arabic },
	{ "bulgarian", &OXTN_bulgarian },
	{ "chinese", &OXTN_chinese },
	{ "english", &OXTN_english },
	{ "greek", &OXTN_greek },
	{ "hebrew", &OXTN_hebrew },
	{ "japanese", &OXTN_japanese },
	{ "korean", &OXTN_korean },
	{ "lithuanian", &OXTN_lithuanian },
	{ "polish", &OXTN_polish },
	{ "roman", &OXTN_roman },
	{ "russian", &OXTN_russian },
	{ "simpleChinese", &OXTN_simple_chinese },
	{ "thai", &OXTN_thai },
	{ "turkish", &OXTN_turkish },
	{ "ukrainian", &OXTN_ukrainian },
	{ "unicode", &OXTN_unicode },
	{ "utf8", &OXTN_utf8 },
	{ "vietnamese", &OXTN_vietnamese },
	{ "w", &OXTN_w_char },
	{ "*", &OXTN_asterisk_char },

	{ "plain", &OXTN_plain },
	{ "bold", &OXTN_bold },
	{ "italic", &OXTN_italic },
	{ "bold-italic", &OXTN_bold_italic },

	{ "unknown", &OXTN_unknown },

	{ "local Mac", &OXTN_local_mac },
	{ "local Win32", &OXTN_local_win32 },
	{ "android", &OXTN_android },
	{ "iphone", &OXTN_iphone },
	{ "wince", &OXTN_wince },

	{ "Mac OS", &OXTN_mac_os },
	{ "Win32", &OXTN_win32 },

	{ "done", &OXTN_done },

	{ "StaticGray", &OXTN_staticgray },
	{ "GrayScale", &OXTN_grayscale },
	{ "StaticColor", &OXTN_staticcolor },
	{ "PseudoColor", &OXTN_pseudocolor },
	{ "TrueColor", &OXTN_truecolor },
	{ "DirectColor", &OXTN_directcolor },

	{ "bounds", &OXTN_bounds },
	{ "pixels", &OXTN_pixels },
	{ "opaque pixels", &OXTN_opaque_pixels },

	{ "desktop", &OXTN_desktop },
	{ "documents", &OXTN_documents },
	{ "engine", &OXTN_engine },
    { "resources", &OXTN_resources },
	{ "fonts", &OXTN_fonts },
	{ "home", &OXTN_home },
	{ "start", &OXTN_start },
	{ "temporary", &OXTN_temporary },
	{ "support", &OXTN_support },

	{ "Apple", &OXTN_apple },
	{ "Control", &OXTN_control },
	{ "Extension", &OXTN_extension },
	{ "Preferences", &OXTN_preferences },
	
	{ "unhandled", &OXTN_unhandled },
	{ "handled", &OXTN_handled },
	{ "passed", &OXTN_passed },

	{ "Page Setup Dialog", &OXTN_page_setup_dialog },
	{ "pagesetup", &OXTN_pagesetup },
	{ "Print Dialog", &OXTN_print_dialog },
	{ "printer", &OXTN_printer },
	{ "Color Chooser", &OXTN_color_chooser },
	{ "color", &OXTN_color },
	{ "File Selector", &OXTN_file_selector },
	{ "file", &OXTN_file },
	{ "folder", &OXTN_folder },
	{ "folders", &OXTN_folders },
	{ "Answer Dialog", &OXTN_answer_dialog },
	{ "Ask Dialog", &OXTN_ask_dialog },

	{ "clear", &OXTN_clear },
	{ "effect", &OXTN_effect },
	{ "error", &OXTN_error },
	{ "information", &OXTN_information },
	{ "password", &OXTN_password },
	{ "program", &OXTN_program },
	{ "question", &OXTN_question },
	{ "record", &OXTN_record },
	{ "titled", &OXTN_titled },
	{ "warning", &OXTN_warning },

	{ "Message Box", &OXTN_messagename },
	{ "msgchanged", &OXTM_msgchanged },
	{ "HyperCard Import Status", &OXTN_hcstat },
	{ "appleEvent", &OXTM_apple_event },
	{ "arrowKey", &OXTM_arrow_key },
	{ "assertError", &OXTM_assert_error },
	{ "backspaceKey", &OXTM_backspace_key },
	{ "closeBackground", &OXTM_close_background },
	{ "closeCard", &OXTM_close_card },
	{ "closeControl", &OXTM_close_control },
	{ "closeField", &OXTM_close_field },
	{ "closeStack", &OXTM_close_stack },
	{ "closeStackRequest", &OXTM_close_stack_request },
	{ "colorChanged", &OXTM_color_changed },
	{ "commandKeyDown", &OXTM_command_key_down },
	{ "controlKeyDown", &OXTM_control_key_down },
	{ "copyKey", &OXTM_copy_key },
	{ "currentTimeChanged", &OXTM_current_time_changed },
	{ "cutKey", &OXTM_cut_key },
	{ "debugStr", &OXTM_debug_str },
	{ "deleteBackground", &OXTM_delete_background },
	{ "deleteButton", &OXTM_delete_button },
	{ "deleteCard", &OXTM_delete_card },
	{ "deleteEPS", &OXTM_delete_eps },
	{ "deleteField", &OXTM_delete_field },
	{ "deleteGraphic", &OXTM_delete_graphic },
	{ "deleteGroup", &OXTM_delete_group },
	{ "deleteImage", &OXTM_delete_image },
	{ "deleteKey", &OXTM_delete_key },
	{ "deleteScrollbar", &OXTM_delete_scrollbar },
	{ "deletePlayer", &OXTM_delete_player },
	{ "deleteStack", &OXTM_delete_stack },
	{ "deleteWidget", &OXTM_delete_widget },
	{ "deleteURL", &OXTM_delete_url },
	{ "desktopChanged", &OXTM_desktop_changed },
	{ "dragDrop", &OXTM_drag_drop },
	{ "dragEnd", &OXTM_drag_end },
	{ "dragEnter", &OXTM_drag_enter },
	{ "dragLeave", &OXTM_drag_leave },
	{ "dragMove", &OXTM_drag_move },
	{ "dragStart", &OXTM_drag_start },
	{ "editScript", &OXTM_edit_script },
	{ "enterInField", &OXTM_enter_in_field },
	{ "enterKey", &OXTM_enter_key },
	{ "errorDialog", &OXTM_error_dialog },
	{ "escapeKey", &OXTM_escape_key },
	{ "eval", &OXTM_eval },
	{ "exitField", &OXTM_exit_field },
	{ "focusIn", &OXTM_focus_in },
	{ "focusOut", &OXTM_focus_out },
	{ "functionKey", &OXTM_function_key },
	{ "getCachedURLs", &OXTM_get_cached_urls },
	{ "getURL", &OXTM_get_url },
	{ "getURLStatus", &OXTM_get_url_status },
	{ "gradientEditEnded", &OXTM_gradient_edit_ended },
	{ "gradientEditStarted", &OXTM_gradient_edit_started },
	{ "help", &OXTM_help },
	{ "hotSpotClicked", &OXTM_hot_spot_clicked },
	{ "iconMenuPick", &OXTM_icon_menu_pick },
	{ "iconMenuOpening", &OXTM_icon_menu_opening },
	{ "statusIconMenuPick", &OXTM_status_icon_menu_pick },
	{ "statusIconMenuOpening", &OXTM_status_icon_menu_opening },
	{ "statusIconClick", &OXTM_status_icon_click },
	{ "statusIconDoubleClick", &OXTM_status_icon_double_click },
	{ "iconifyStack", &OXTM_iconify_stack },
	{ "idChanged", &OXTM_id_changed },
	{ "idle", &OXTM_idle },
	{ "internal", &OXTM_internal },
	{ "internal2", &OXTM_internal2 },
	{ "internal3", &OXTM_internal3 },
	{ "keyDown", &OXTM_key_down },
	{ "keyUp", &OXTM_key_up },
	{ "keyboardActivated", &OXTM_keyboard_activated },
	{ "keyboardDeactivated", &OXTM_keyboard_deactivated },
	{ "libraryStack", &OXTM_library_stack },
	{ "linkClicked", &OXTM_link_clicked },
	{ "loadURL", &OXTM_load_url },
	{ "mainStackChanged", &OXTM_main_stack_changed },
	{ "_mainStacksChanged", &OXTM_main_stacks_changed },
	{ "menuPick", &OXTM_menu_pick },
	{ "message", &OXTM_message },
	{ "messageHandled", &OXTM_message_handled },
	{ "messageNotHandled", &OXTM_message_not_handled },
	{ "mouseDoubleDown", &OXTM_mouse_double_down },
	{ "mouseDoubleUp", &OXTM_mouse_double_up },
	{ "mouseDown", &OXTM_mouse_down },
	{ "mouseDownInBackdrop", &OXTM_mouse_down_in_backdrop },
	{ "mouseEnter", &OXTM_mouse_enter },
	{ "mouseLeave", &OXTM_mouse_leave },
	{ "mouseMove", &OXTM_mouse_move },
	{ "mouseRelease", &OXTM_mouse_release },
	{ "mouseStillDown", &OXTM_mouse_still_down },
	{ "mouseUp", &OXTM_mouse_up },
	{ "mouseUpInBackdrop", &OXTM_mouse_up_in_backdrop },
	{ "mouseWithin", &OXTM_mouse_within },
	{ "moveControl", &OXTM_move_control },
	{ "moveStack", &OXTM_move_stack },
	{ "moveStopped", &OXTM_move_stopped },
	{ "movieTouched", &OXTM_movie_touched },
	{ "nameChanged", &OXTM_name_changed },
	{ "newBackground", &OXTM_new_background },
	{ "newCard", &OXTM_new_card },
	{ "newStack", &OXTM_new_stack },
	{ "newTool", &OXTM_new_tool },
	{ "nodeChanged", &OXTM_node_changed },
	{ "objectSelectionEnded", &OXTM_object_selection_ended },
	{ "objectSelectionStarted", &OXTM_object_selection_started },
	{ "openBackground", &OXTM_open_background },
	{ "openCard", &OXTM_open_card },
	{ "openControl", &OXTM_open_control },
	{ "openField", &OXTM_open_field },
	{ "openStack", &OXTM_open_stack },
	{ "optionKeyDown", &OXTM_option_key_down },
	{ "pasteKey", &OXTM_paste_key },
	{ "playPaused", &OXTM_play_paused },
    { "playRateChanged", &OXTM_play_rate_changed },
	{ "playStarted", &OXTM_play_started },
	{ "playStopped", &OXTM_play_stopped },
	{ "postURL", &OXTM_post_url },
	{ "preOpenBackground", &OXTM_preopen_background },
	{ "preOpenCard", &OXTM_preopen_card },
	{ "preOpenControl", &OXTM_preopen_control },
	{ "preOpenStack", &OXTM_preopen_stack },
	{ "propertyChanged", &OXTM_property_changed },
	{ "putURL", &OXTM_put_url },
	{ "QTDebugStr", &OXTM_qtdebugstr },
	{ "rawKeyDown", &OXTM_raw_key_down },
	{ "rawKeyUp", &OXTM_raw_key_up },
	{ "relaunch", &OXTM_relaunch },
	{ "releaseStack", &OXTM_release_stack },
	{ "reloadStack", &OXTM_reload_stack },
	{ "resizeControl", &OXTM_resize_control },
	{ "resizeControlEnded", &OXTM_resize_control_ended },
	{ "resizeControlStarted", &OXTM_resize_control_started },
	{ "resizeStack", &OXTM_resize_stack },
	{ "resolutionError", &OXTM_resolution_error },
	{ "resume", &OXTM_resume },
	{ "resumeStack", &OXTM_resume_stack },
	{ "returnInField", &OXTM_return_in_field },
	{ "returnKey", &OXTM_return_key },
	{ "saveStackRequest", &OXTM_save_stack_request },
	{ "scriptParsingError", &OXTM_script_error },
	{ "scriptExecutionError", &OXTM_script_execution_error },
	{ "scrollbarBeginning", &OXTM_scrollbar_beginning },
	{ "scrollbarDrag", &OXTM_scrollbar_drag },
	{ "scrollbarEnd", &OXTM_scrollbar_end },
	{ "scrollbarLineDec", &OXTM_scrollbar_line_dec },
	{ "scrollbarLineInc", &OXTM_scrollbar_line_inc },
	{ "scrollbarPageDec", &OXTM_scrollbar_page_dec },
	{ "scrollbarPageInc", &OXTM_scrollbar_page_inc },
	{ "selectedObjectChanged", &OXTM_selected_object_changed },
	{ "selectionChanged", &OXTM_selection_changed },
	{ "shell", &OXTM_shell },
	{ "signal", &OXTM_signal },
	{ "shutDown", &OXTM_shut_down },
	{ "shutDownRequest", &OXTM_shut_down_request },
	{ "socketError", &OXTM_socket_error },
	{ "socketClosed", &OXTM_socket_closed },
	{ "socketTimeout", &OXTM_socket_timeout },
	{ "startUp", &OXTM_start_up },
	{ "suspend", &OXTM_suspend },
	{ "suspendStack", &OXTM_suspend_stack },
	{ "tabKey", &OXTM_tab_key },
	{ "textChanged", &OXTM_text_changed },
	{ "trace", &OXTM_trace },
	{ "traceBreak", &OXTM_trace_break },
	{ "traceDone", &OXTM_trace_done },
	{ "traceError", &OXTM_trace_error },
	{ "undoChanged", &OXTM_undo_changed },
	{ "undoKey", &OXTM_undo_key },
	{ "uniconifyStack", &OXTM_uniconify_stack },
	{ "unloadURL", &OXTM_unload_url },
	{ "updateScreen", &OXTM_update_screen },
	{ "updateVariable", &OXTM_update_var },
	{ "systemAppearanceChanged", &OXTM_system_appearance_changed },

#ifdef FEATURE_PLATFORM_URL
	{ "urlProgress", &OXTM_url_progress },
#endif
    
    { "deleteAudioclip", &OXTM_delete_audioclip },
    { "deleteVideoclip", &OXTM_delete_videoclip },
    { "newAudioclip", &OXTM_new_audioclip },
    { "newVideoclip", &OXTM_new_videoclip },
    
    { "(Default)", &OXTN_font_default },
    { "(Styled Text)", &OXTN_font_usertext },
    { "(Menu)", &OXTN_font_menutext },
    { "(Text)", &OXTN_font_content },
    { "(Message)", &OXTN_font_message },
    { "(Tooltip)", &OXTN_font_tooltip },
    { "(System)", &OXTN_font_system },
};

void X_initialize_names(void)
{
    for(size_t i = 0; i < sizeof(kInitialNames) / sizeof(kInitialNames[0]); i++)
    {
        OXTMust(OXTNameCreateWithNativeChars((const char_t*)kInitialNames[i].cstring, OXTCStringLength(kInitialNames[i].cstring), *kInitialNames[i].name_var));
    }
}

void OXTU_finalize_names(void)
{
    for(size_t i = 0; i < sizeof(kInitialNames) / sizeof(kInitialNames[0]); i++)
    {
        OXTValueRelease(*kInitialNames[i].name_var);
    }
}
