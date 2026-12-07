#include <unistd.h>
#include <signal.h>

#include "terminal/mouse.h"
#include "terminal/style.h"

static volatile sig_atomic_t mouse_enabled = 0;

void mouse_on(void)
{
	if (mouse_enabled || !terminal_supports_xterm_extensions()) {
		return;
	}

	write(STDOUT_FILENO, "\033[?1000h", 8); // click event
	write(STDOUT_FILENO, "\033[?1006h", 8); // SGR format

	mouse_enabled = 1;
}

void mouse_off(void)
{
	if (!mouse_enabled) {
		return;
	}

	write(STDOUT_FILENO, "\033[?1000l", 8);
	write(STDOUT_FILENO, "\033[?1006l", 8);

	mouse_enabled = 0;
}
