#ifndef MM_PLINFO_H
#define MM_PLINFO_H

typedef enum {
	PT_NEVER = 0,
	PT_STARTUP,
	PT_CHANGELEVEL,
	PT_ANYTIME,
	PT_PAUSABLE,
} PLUG_LOADTIME;

typedef enum {
	PNL_NULL = 0,
	PNL_INI_DELETED,
	PNL_FILE_NEWER,
	PNL_COMMAND,
	PNL_CMD_FORCED,
	PNL_PLUGIN,
	PNL_PLG_FORCED,
	PNL_RELOAD,
} PL_UNLOAD_REASON;

typedef struct {
	const char *ifvers;
	const char *name;
	const char *version;
	const char *date;
	const char *author;
	const char *url;
	const char *logtag;
	PLUG_LOADTIME loadable;
	PLUG_LOADTIME unloadable;
} plugin_info_t;

typedef plugin_info_t *plid_t;

#ifndef PLID
#define PLID &Plugin_info
#endif

extern plugin_info_t Plugin_info;

#endif /* MM_PLINFO_H */
