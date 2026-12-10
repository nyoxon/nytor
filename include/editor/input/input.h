#ifndef EDITOR_INPUT_H
#define EDITOR_INPUT_H

#include "terminal/input.h"
#include "editor/input/keyboard.h"
#include "editor/input/mouse.h"
#include "editor/input/window.h"

typedef enum {
	RENDER_NONE = 0,
	RENDER_PROMPT = 1,
	RENDER_EDITOR = 2,
} RenderNeed;

int editor_handle_input(
	Editor* editor, struct event event, RenderNeed* need);
void editor_handle_file_change(Editor* editor);

#endif
