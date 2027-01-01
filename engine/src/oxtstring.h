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


#include "typedefs.h"


extern const uint1 OXTisotranslations[256];
extern const uint1 OXTmactranslations[256];

extern const char * const OXTtoolnames[];

extern const uint4 OXTbuildnumber;

extern const char * const OXTcopystring;
extern const char * const OXTstandardstring;
extern const char * const OXTdialogstring;
extern const char * const OXTmovablestring;
extern const char * const OXTpalettestring;
extern const char * const OXTsheetstring;
extern const char * const OXTdrawerstring;
extern const char * const OXTmodalstring;
extern const char * const OXTmodelessstring;
extern const char * const OXTtoplevelstring;
extern const char * const OXTtransparentstring;
extern const char * const OXTopaquestring;
extern const char * const OXTrectanglestring;
extern const char * const OXTshadowstring;
extern const char * const OXTscrollingstring;
extern const char * const OXTroundrectstring;
extern const char * const OXTcheckboxstring;
extern const char * const OXTradiobuttonstring;
extern const char * const OXTlinestring;
extern const char * const OXTpolygonstring;
extern const char * const OXTarcstring;
extern const char * const OXTovalstring;
extern const char * const OXTregularstring;
extern const char * const OXTcurvestring;
extern const char * const OXTtextstring;
extern const char * const OXTleftstring;
extern const char * const OXTcenterstring;
extern const char * const OXTrightstring;
extern const char * const OXTjustifystring;
extern const char * const OXTplainstring;
extern const char * const OXTmixedstring;
extern const char * const OXTboxstring;
extern const char * const OXTthreedboxstring;
extern const char * const OXTunderlinestring;
extern const char * const OXTstrikeoutstring;
extern const char * const OXTgroupstring;
extern const char * const OXTlinkstring;
extern const char * const OXTtruestring;
extern const char * const OXTfalsestring;
extern const char * const OXTdownstring;
extern const char * const OXTupstring;
extern const char * const OXTshiftstring;
extern const char * const OXTcommandstring;
extern const char * const OXTcontrolstring;
extern const char * const OXTmod1string;
extern const char * const OXTpulldownstring;
extern const char * const OXTpopupstring;
extern const char * const OXToptionstring;
extern const char * const OXTcascadestring;
extern const char * const OXTcombostring;
extern const char * const OXTtabstring;
extern const char * const OXTstackstring;
extern const char * const OXTaudiostring;
extern const char * const OXTvideostring;
extern const char * const OXTdefaultstring;
extern const char * const OXTtitlestring;
extern const char * const OXTmenustring;
extern const char * const OXTminimizestring;
extern const char * const OXTmaximizestring;
extern const char * const OXTclosestring;
extern const char * const OXTmetalstring;
extern const char * const OXTutilitystring;
extern const char * const OXTnoshadowstring;
extern const char * const OXTforcetaskbarstring;
extern const char * const OXTunicodestring;
extern const char * const OXTnativestring;

extern const char * const OXTbackgroundstring;
extern const char * const OXTcardstring;
extern const char * const OXTbuttonstring;
extern const char * const OXTgraphicstring;
extern const char * const OXTepsstring;
extern const char * const OXTscrollbarstring;
extern const char * const OXTplayerstring;
extern const char * const OXTscalestring;
extern const char * const OXTprogressstring;
extern const char * const OXTimagestring;
extern const char * const OXTfieldstring;
extern const char * const OXTcolorstring;
extern const char * const OXTmagnifierstring;
extern const char * const OXTwidgetstring;

extern const char * const OXTnotfoundstring;
extern const char * const OXTplatformstring;
extern const char * const OXTlnfamstring;
extern const char * const OXTlnfmacstring;
extern const char * const OXTlnfmotifstring;
extern const char * const OXTlnfwinstring;
extern const char * const OXTuntitledstring;
extern const char * const OXTapplicationstring;
extern const char * const OXTanswernamestring;
extern const char * const OXTasknamestring;
extern const char * const OXTfsnamestring;
extern const char * const OXTcsnamestring;
extern const char * const OXThelpnamestring;
extern const char * const OXThomenamestring;
extern const char * const OXThcstatnamestring;
extern const char * const OXTmessagenamestring;
extern const char * const OXTdonestring;
extern const char * const OXTnullstring;
extern const char * const OXTintersectstring;
extern const char * const OXTsurroundstring;
extern const char * const OXTtopstring;
extern const char * const OXTbottomstring;
extern const char * const OXTcancelstring;

extern const char * const OXTliststylestrings[];
extern const char * const OXTtextalignstrings[];

extern OXTNameRef OXTN_msg;
extern OXTNameRef OXTN_each;
extern OXTNameRef OXTN_it;

extern OXTNameRef OXTN_cancel;

extern OXTNameRef OXTN_default_text_font;
extern OXTNameRef OXTN_platform_string;
extern OXTNameRef OXTN_version_string;

extern OXTNameRef OXTN_style;
extern OXTNameRef OXTN_metadata;
extern OXTNameRef OXTN_runs;

extern OXTNameRef OXTN_down;
extern OXTNameRef OXTN_up;

extern OXTNameRef OXTN_empty;
extern OXTNameRef OXTN_files;
extern OXTNameRef OXTN_image;
extern OXTNameRef OXTN_objects;
extern OXTNameRef OXTN_private;
extern OXTNameRef OXTN_text;
//extern OXTNameRef OXTN_unicode;
extern OXTNameRef OXTN_styles;
extern OXTNameRef OXTN_styledtext;
extern OXTNameRef OXTN_rtftext;
extern OXTNameRef OXTN_htmltext;
extern OXTNameRef OXTN_png;
extern OXTNameRef OXTN_gif;
extern OXTNameRef OXTN_jpeg;
extern OXTNameRef OXTN_rtf;
extern OXTNameRef OXTN_html;
extern OXTNameRef OXTN_win_bitmap;
extern OXTNameRef OXTN_win_metafile;
extern OXTNameRef OXTN_win_enh_metafile;

extern OXTNameRef OXTN_browser;
extern OXTNameRef OXTN_command_line;
extern OXTNameRef OXTN_development;
extern OXTNameRef OXTN_development_cmdline;
extern OXTNameRef OXTN_helper_application;
extern OXTNameRef OXTN_installer;
extern OXTNameRef OXTN_installer_cmdline;
extern OXTNameRef OXTN_mobile;
extern OXTNameRef OXTN_player;
extern OXTNameRef OXTN_server;
extern OXTNameRef OXTN_standalone_application;

extern OXTNameRef OXTN_all;
extern OXTNameRef OXTN_auto_key;
extern OXTNameRef OXTN_disk;
extern OXTNameRef OXTN_activate;
extern OXTNameRef OXTN_high_level;
extern OXTNameRef OXTN_system;

extern OXTNameRef OXTN_ansi;
extern OXTNameRef OXTN_arabic;
extern OXTNameRef OXTN_bulgarian;
extern OXTNameRef OXTN_chinese;
extern OXTNameRef OXTN_english;
extern OXTNameRef OXTN_greek;
extern OXTNameRef OXTN_hebrew;
extern OXTNameRef OXTN_japanese;
extern OXTNameRef OXTN_korean;
extern OXTNameRef OXTN_lithuanian;
extern OXTNameRef OXTN_polish;
extern OXTNameRef OXTN_roman;
extern OXTNameRef OXTN_russian;
extern OXTNameRef OXTN_simple_chinese;
extern OXTNameRef OXTN_thai;
extern OXTNameRef OXTN_turkish;
extern OXTNameRef OXTN_ukrainian;
extern OXTNameRef OXTN_unicode;
extern OXTNameRef OXTN_utf8;
extern OXTNameRef OXTN_vietnamese;
extern OXTNameRef OXTN_w_char;
extern OXTNameRef OXTN_asterisk_char;

extern OXTNameRef OXTN_plain;
extern OXTNameRef OXTN_bold;
extern OXTNameRef OXTN_italic;
extern OXTNameRef OXTN_bold_italic;

extern OXTNameRef OXTN_unknown;
extern OXTNameRef OXTN_x86;
extern OXTNameRef OXTN_x86_64;
extern OXTNameRef OXTN_motorola_powerpc;
extern OXTNameRef OXTN_i386;
extern OXTNameRef OXTN_arm;
// SN-2015-01-07: [[ iOS-64bit ]] ARM64 added
extern OXTNameRef OXTN_arm64;

extern OXTNameRef OXTN_local_mac;
extern OXTNameRef OXTN_local_win32;
extern OXTNameRef OXTN_android;
extern OXTNameRef OXTN_iphone;
extern OXTNameRef OXTN_wince;

extern OXTNameRef OXTN_mac_os;
extern OXTNameRef OXTN_win32;

extern OXTNameRef OXTN_done;

extern OXTNameRef OXTN_staticgray;
extern OXTNameRef OXTN_grayscale;
extern OXTNameRef OXTN_staticcolor;
extern OXTNameRef OXTN_pseudocolor;
extern OXTNameRef OXTN_truecolor;
extern OXTNameRef OXTN_directcolor;

extern OXTNameRef OXTN_bounds;
extern OXTNameRef OXTN_pixels;
extern OXTNameRef OXTN_opaque_pixels;

extern OXTNameRef OXTN_desktop;
extern OXTNameRef OXTN_documents;
extern OXTNameRef OXTN_engine;
extern OXTNameRef OXTN_resources;
extern OXTNameRef OXTN_fonts;
extern OXTNameRef OXTN_home;
extern OXTNameRef OXTN_start;
//extern OXTNameRef OXTN_system;
extern OXTNameRef OXTN_temporary;
extern OXTNameRef OXTN_support;

extern OXTNameRef OXTN_apple;
extern OXTNameRef OXTN_control;
extern OXTNameRef OXTN_extension;
extern OXTNameRef OXTN_preferences;

extern OXTNameRef OXTN_unhandled;
extern OXTNameRef OXTN_handled;
extern OXTNameRef OXTN_passed;

extern OXTNameRef OXTN_page_setup_dialog;
extern OXTNameRef OXTN_pagesetup;
extern OXTNameRef OXTN_print_dialog;
extern OXTNameRef OXTN_printer;
extern OXTNameRef OXTN_color_chooser;
extern OXTNameRef OXTN_color;
extern OXTNameRef OXTN_file_selector;
extern OXTNameRef OXTN_file;
//extern OXTNameRef OXTN_files;
extern OXTNameRef OXTN_folder;
extern OXTNameRef OXTN_folders;
extern OXTNameRef OXTN_answer_dialog;
extern OXTNameRef OXTN_ask_dialog;

//extern OXTNameRef OXTN_plain;
extern OXTNameRef OXTN_clear;
//extern OXTNameRef OXTN_color;
extern OXTNameRef OXTN_effect;
extern OXTNameRef OXTN_error;
//extern OXTNameRef OXTN_file;
//extern OXTNameRef OXTN_folder;
extern OXTNameRef OXTN_information;
extern OXTNameRef OXTN_password;
//extern OXTNameRef OXTN_printer;
extern OXTNameRef OXTN_program;
extern OXTNameRef OXTN_question;
extern OXTNameRef OXTN_record;
extern OXTNameRef OXTN_titled;
extern OXTNameRef OXTN_warning;

extern OXTNameRef OXTN_messagename;
extern OXTNameRef OXTM_msgchanged;
extern OXTNameRef OXTN_hcstat;

extern OXTNameRef OXTM_apple_event;
extern OXTNameRef OXTM_arrow_key;
extern OXTNameRef OXTM_assert_error;
extern OXTNameRef OXTM_backspace_key;
extern OXTNameRef OXTM_close_background;
extern OXTNameRef OXTM_close_card;
extern OXTNameRef OXTM_close_control;
extern OXTNameRef OXTM_close_field;
extern OXTNameRef OXTM_close_stack;
extern OXTNameRef OXTM_close_stack_request;
extern OXTNameRef OXTM_color_changed;
extern OXTNameRef OXTM_command_key_down;
extern OXTNameRef OXTM_control_key_down;
extern OXTNameRef OXTM_copy_key;
extern OXTNameRef OXTM_current_time_changed;
extern OXTNameRef OXTM_cut_key;
extern OXTNameRef OXTM_debug_str;

extern OXTNameRef OXTM_delete_background;
extern OXTNameRef OXTM_delete_button;
extern OXTNameRef OXTM_delete_card;
extern OXTNameRef OXTM_delete_eps;
extern OXTNameRef OXTM_delete_field;
extern OXTNameRef OXTM_delete_graphic;
extern OXTNameRef OXTM_delete_group;
extern OXTNameRef OXTM_delete_image;
extern OXTNameRef OXTM_delete_scrollbar;
extern OXTNameRef OXTM_delete_player;
extern OXTNameRef OXTM_delete_stack;
extern OXTNameRef OXTM_delete_widget;

extern OXTNameRef OXTM_delete_key;
extern OXTNameRef OXTM_delete_url;
extern OXTNameRef OXTM_desktop_changed;
extern OXTNameRef OXTM_drag_drop;
extern OXTNameRef OXTM_drag_end;
extern OXTNameRef OXTM_drag_enter;
extern OXTNameRef OXTM_drag_leave;
extern OXTNameRef OXTM_drag_move;
extern OXTNameRef OXTM_drag_start;
extern OXTNameRef OXTM_edit_script;
extern OXTNameRef OXTM_enter_in_field;
extern OXTNameRef OXTM_enter_key;
extern OXTNameRef OXTM_error_dialog;
extern OXTNameRef OXTM_escape_key;
extern OXTNameRef OXTM_eval;
extern OXTNameRef OXTM_exit_field;
extern OXTNameRef OXTM_focus_in;
extern OXTNameRef OXTM_focus_out;
extern OXTNameRef OXTM_function_key;
extern OXTNameRef OXTM_get_cached_urls;
extern OXTNameRef OXTM_get_url;
extern OXTNameRef OXTM_get_url_status;

// MM-2012-11-06: [[ Property Listener ]]
extern OXTNameRef OXTM_gradient_edit_ended;
extern OXTNameRef OXTM_gradient_edit_started;

extern OXTNameRef OXTM_help;
extern OXTNameRef OXTM_hot_spot_clicked;
extern OXTNameRef OXTM_icon_menu_pick;
extern OXTNameRef OXTM_icon_menu_opening;
extern OXTNameRef OXTM_status_icon_menu_pick;
extern OXTNameRef OXTM_status_icon_menu_opening;
extern OXTNameRef OXTM_status_icon_click;
extern OXTNameRef OXTM_status_icon_double_click;
extern OXTNameRef OXTM_iconify_stack;
extern OXTNameRef OXTM_id_changed;
extern OXTNameRef OXTM_idle;
extern OXTNameRef OXTM_license;
extern OXTNameRef OXTM_internal;
extern OXTNameRef OXTM_internal2;
extern OXTNameRef OXTM_internal3;
extern OXTNameRef OXTM_key_down;
extern OXTNameRef OXTM_key_up;
extern OXTNameRef OXTM_keyboard_activated;
extern OXTNameRef OXTM_keyboard_deactivated;
extern OXTNameRef OXTM_library_stack;
extern OXTNameRef OXTM_link_clicked;
extern OXTNameRef OXTM_load_url;
extern OXTNameRef OXTM_main_stack_changed;

// MW-2013-03-20: [[ MainStacksChanged ]]
extern OXTNameRef OXTM_main_stacks_changed;

extern OXTNameRef OXTM_menu_pick;
extern OXTNameRef OXTM_message;
extern OXTNameRef OXTM_message_handled;
extern OXTNameRef OXTM_message_not_handled;
extern OXTNameRef OXTM_mouse_double_down;
extern OXTNameRef OXTM_mouse_double_up;
extern OXTNameRef OXTM_mouse_down;
extern OXTNameRef OXTM_mouse_down_in_backdrop;
extern OXTNameRef OXTM_mouse_enter;
extern OXTNameRef OXTM_mouse_leave;
extern OXTNameRef OXTM_mouse_move;
extern OXTNameRef OXTM_mouse_release;
extern OXTNameRef OXTM_mouse_still_down;
extern OXTNameRef OXTM_mouse_up;
extern OXTNameRef OXTM_mouse_up_in_backdrop;
extern OXTNameRef OXTM_mouse_within;
extern OXTNameRef OXTM_move_control;
extern OXTNameRef OXTM_move_stack;
extern OXTNameRef OXTM_move_stopped;
extern OXTNameRef OXTM_movie_touched;
extern OXTNameRef OXTM_name_changed;
extern OXTNameRef OXTM_new_background;
extern OXTNameRef OXTM_new_card;
extern OXTNameRef OXTM_new_stack;
extern OXTNameRef OXTM_new_tool;
extern OXTNameRef OXTM_node_changed;

// MM-2012-11-05: [[ Object selection started/ended message ]]
extern OXTNameRef OXTM_object_selection_ended;
extern OXTNameRef OXTM_object_selection_started;

extern OXTNameRef OXTM_open_background;
extern OXTNameRef OXTM_open_control;
extern OXTNameRef OXTM_open_card;
extern OXTNameRef OXTM_open_field;
extern OXTNameRef OXTM_open_stack;
extern OXTNameRef OXTM_option_key_down;
extern OXTNameRef OXTM_paste_key;
extern OXTNameRef OXTM_play_paused;
extern OXTNameRef OXTM_play_rate_changed;
extern OXTNameRef OXTM_play_started;
extern OXTNameRef OXTM_play_stopped;
extern OXTNameRef OXTM_post_url;
extern OXTNameRef OXTM_preopen_background;
extern OXTNameRef OXTM_preopen_card;
extern OXTNameRef OXTM_preopen_control;
extern OXTNameRef OXTM_preopen_stack;

// MM-2012-09-05: [[ Property Listener ]]
extern OXTNameRef OXTM_property_changed;

extern OXTNameRef OXTM_put_url;
extern OXTNameRef OXTM_qtdebugstr;
extern OXTNameRef OXTM_raw_key_down;
extern OXTNameRef OXTM_raw_key_up;
#ifdef FEATURE_RELAUNCH_SUPPORT
extern OXTNameRef OXTM_relaunch;
#endif
extern OXTNameRef OXTM_release_stack;
extern OXTNameRef OXTM_reload_stack;
extern OXTNameRef OXTM_resize_control;

// MM-2012-11-06: [[ Property Listener ]]
extern OXTNameRef OXTM_resize_control_ended;
extern OXTNameRef OXTM_resize_control_started;

extern OXTNameRef OXTM_resize_stack;
extern OXTNameRef OXTM_resolution_error;
extern OXTNameRef OXTM_resume;
extern OXTNameRef OXTM_resume_stack;
extern OXTNameRef OXTM_return_in_field;
extern OXTNameRef OXTM_return_key;
extern OXTNameRef OXTM_save_stack_request;
extern OXTNameRef OXTM_script_error;
extern OXTNameRef OXTM_script_execution_error;
extern OXTNameRef OXTM_scrollbar_beginning;
extern OXTNameRef OXTM_scrollbar_drag;
extern OXTNameRef OXTM_scrollbar_end;
extern OXTNameRef OXTM_scrollbar_line_dec;
extern OXTNameRef OXTM_scrollbar_line_inc;
extern OXTNameRef OXTM_scrollbar_page_dec;
extern OXTNameRef OXTM_scrollbar_page_inc;
extern OXTNameRef OXTM_selected_object_changed;
extern OXTNameRef OXTM_selection_changed;
extern OXTNameRef OXTM_signal;
extern OXTNameRef OXTM_shell;
extern OXTNameRef OXTM_shut_down;
extern OXTNameRef OXTM_shut_down_request;
extern OXTNameRef OXTM_socket_error;
extern OXTNameRef OXTM_socket_closed;
extern OXTNameRef OXTM_socket_timeout;
extern OXTNameRef OXTM_start_up;
extern OXTNameRef OXTM_suspend;
extern OXTNameRef OXTM_suspend_stack;
extern OXTNameRef OXTM_tab_key;
extern OXTNameRef OXTM_text_changed;
extern OXTNameRef OXTM_trace;
extern OXTNameRef OXTM_trace_break;
extern OXTNameRef OXTM_trace_done;
extern OXTNameRef OXTM_trace_error;

extern OXTNameRef OXTM_undo_changed;
extern OXTNameRef OXTM_undo_key;
extern OXTNameRef OXTM_uniconify_stack;
extern OXTNameRef OXTM_unload_url;
extern OXTNameRef OXTM_update_var;

#ifdef FEATURE_PLATFORM_URL
extern OXTNameRef OXTM_url_progress;
#endif

// AL-2014-11-27: [[ NewIdeMEssages ]] Add new ide messages
extern OXTNameRef OXTM_delete_audioclip;
extern OXTNameRef OXTM_delete_videoclip;
extern OXTNameRef OXTM_new_audioclip;
extern OXTNameRef OXTM_new_videoclip;

// Names for the "special" fonts that resolve to the platform's default font
extern OXTNameRef OXTN_font_default;          // Default font for this control type
extern OXTNameRef OXTN_font_usertext;         // User-styleable text (e.g. RichText)
extern OXTNameRef OXTN_font_menutext;         // Menu items
extern OXTNameRef OXTN_font_content;          // Control contents
extern OXTNameRef OXTN_font_message;          // Message boxes and status messages
extern OXTNameRef OXTN_font_tooltip;          // Tooltip text
extern OXTNameRef OXTN_font_system;           // Anything else not covered above

extern OXTNameRef OXTM_system_appearance_changed;
