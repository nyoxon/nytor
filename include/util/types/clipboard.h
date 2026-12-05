#ifndef CLIPBOARD_H
#define CLIPBOARD_H

/*

*/

#include <stddef.h>

#include "util/types/u32string.h"

enum clipboard_backend {
	CLIPBOARD_NONE,
	CLIPBOARD_WL,
	CLIPBOARD_XCLIP,
	CLIPBOARD_XSEL
};

typedef struct {
	u32string text;
} Clipboard;

Clipboard clipboard_new(void);
void clipboard_free(Clipboard* cb);

size_t clipboard_count_newlines(const Clipboard* cb);

void detect_clipboard_backend(void);

void clipboard_set(u32string* text);
u32string clipboard_get(void);

extern enum clipboard_backend CB_BACKEND;

#endif
