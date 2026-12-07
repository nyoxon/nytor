/// @file terminal.c
///
/// @brief Implementation of editor actions

#include <string.h>
#include <stdio.h>
#include <errno.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <poll.h>
#include <sys/wait.h>
#ifdef __FreeBSD__
#include <libutil.h>
#else
#include <pty.h>
#endif
#include <pwd.h>

#include "editor/core/action.h"

// --- TERMINAL ---

static int write_all(int fd, const char* data, size_t size)
{
	size_t written = 0;

	while (written < size) {
		ssize_t n = write(fd, data + written, size - written);

		if (n < 0 && errno == EINTR) {
			continue;
		}

		if (n <= 0) {
			return -1;
		}

		written += (size_t)n;
	}

	return 0;
}

static void reset_child_signals(void)
{
	struct sigaction sa = {0};
	sa.sa_handler = SIG_DFL;
	sigemptyset(&sa.sa_mask);

	const int signals[] = {
		SIGINT,
		SIGTERM,
		SIGHUP,
		SIGQUIT,
		SIGTSTP,
		SIGTTIN,
		SIGTTOU,
		SIGWINCH,
		SIGABRT,
		SIGSEGV,
		SIGILL,
		SIGBUS,
		SIGFPE,
		SIGPIPE};

	for (size_t i = 0; i < sizeof signals / sizeof signals[0]; i++) {
		sigaction(signals[i], &sa, NULL);
	}
}

static const char*
configured_shell(Editor* editor, Result* result, int show_error)
{
	const char* shell = editor->config.shell;
	if (editor->config.auto_shell) {
		struct passwd* pw = getpwuid(getuid());

		if (pw == NULL) {
			result_set_error(
				result,
				ERROR_INVALID_ARGUMENT,
				"editor_open_terminal: could not determine "
				"the user's shell");

			if (editor->debug_mode) {
				log_write(
					&editor->log,
					"editor_open_terminal: %s",
					strerror(errno));
			}

			if (show_error && result) {
				prompt_init(
					&editor->status_bar,
					result_reason(result),
					PT_INFO);
			}

			return NULL;
		}

		shell = pw->pw_shell;
	}

	if (shell == NULL || shell[0] == '\0') {
		result_set_error(
			result,
			ERROR_INVALID_ARGUMENT,
			"editor_open_terminal: shell is empty");

		if (show_error && result) {
			prompt_init(
				&editor->status_bar, result_reason(result), PT_INFO);
		}

		return NULL;
	}

	return shell;
}

static int run_terminal_session(
	Editor* editor,
	const char* shell,
	Result* result,
	int show_error);

/// @details
///
/// Use the shell specified in the configuration
/// file, or attempt to use the user session's default shell.
/// Fails if no shell can be obtained
///
/// Runs the shell in a PTY while forwarding input,
/// output, and size changes.
int editor_open_terminal(
	Editor* editor, Result* result, int show_error)
{
	result_ok(result);
	const char* shell = configured_shell(editor, result, show_error);

	if (shell == NULL) {
		return EIE_NOT_FATAL_ERROR;
	}

	return run_terminal_session(editor, shell, result, show_error);
}

static int run_terminal_session(
	Editor* editor, const char* shell, Result* result, int show_error)
{
	clean_terminal();
	mouse_off();

	struct winsize ws = {
		.ws_row = (unsigned short)(editor->tsize.rows + 1),
		.ws_col = (unsigned short)(editor->tsize.cols + 1)};

	int master;
	pid_t pid;

	pid = forkpty(&master, NULL, NULL, &ws);

	if (pid == -1) {
		result_set_error(result, ERROR_FILE_HANDLE, strerror(errno));

		if (show_error && result) {
			prompt_init(
				&editor->status_bar, strerror(errno), PT_INFO);
		}

		mouse_on();

		return EIE_NOT_FATAL_ERROR;
	}

	if (pid == 0) {
		reset_child_signals();
		signal(SIGINT, SIG_DFL);
		execlp(shell, shell, "-i", NULL);

		_exit(1);
	}

	struct pollfd fds[2] = {
		{.fd = STDIN_FILENO, .events = POLLIN},

		{.fd = master, .events = POLLIN}};

	char buffer[4096];
	int child_exited = 0;
	int transport_failed = 0;
	int status = 0;
	int input_open = 1;
	struct winsize last_ws = ws;

	while (!child_exited) {
		int ret;

		do {
			ret = poll(fds, 2, 100);
		} while (ret < 0 && errno == EINTR);

		if (ret < 0) {
			result_set_error(
				result, ERROR_FILE_HANDLE, strerror(errno));

			if (show_error && result) {
				prompt_init(
					&editor->status_bar, strerror(errno), PT_INFO);
			}

			transport_failed = 1;
			break;
		}

		struct winsize current_ws;

		if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &current_ws) == 0 &&
			current_ws.ws_row != 0 && current_ws.ws_col != 0 &&
			(current_ws.ws_row != last_ws.ws_row ||
			 current_ws.ws_col != last_ws.ws_col))
		{
			if (ioctl(master, TIOCSWINSZ, &current_ws) == 0) {
				last_ws = current_ws;
			}
		}

		if (input_open && (fds[0].revents & POLLIN)) {
			ssize_t n = read(STDIN_FILENO, buffer, sizeof buffer);

			if (n > 0) {
				if (write_all(master, buffer, (size_t)n) < 0) {
					transport_failed = 1;
					break;
				}
			}

			else if (n == 0 || (errno != EINTR && errno != EAGAIN)) {
				input_open = 0;
				fds[0].fd = -1;
			}
		}

		if (input_open &&
			(fds[0].revents & (POLLERR | POLLHUP | POLLNVAL)))
		{
			input_open = 0;
			fds[0].fd = -1;
		}

		if (fds[1].revents & POLLIN) {
			ssize_t n = read(master, buffer, sizeof buffer);

			if (n > 0) {
				if (write_all(STDOUT_FILENO, buffer, (size_t)n) < 0) {
					transport_failed = 1;
					break;
				}
			}

			else if (
				n < 0 && errno != EINTR && errno != EAGAIN &&
				errno != EIO)
			{
				result_set_error(
					result, ERROR_FILE_HANDLE, strerror(errno));

				transport_failed = 1;
				break;
			}
		}

		if (fds[1].revents & (POLLERR | POLLHUP | POLLNVAL)) {
			// drain any bytes still queued before
			// treating the PTY as closed
			ssize_t n = read(master, buffer, sizeof buffer);

			if (n > 0) {
				write_all(STDOUT_FILENO, buffer, (size_t)n);
			}

			else {
				// EIO here is the usual Linux
				/// indication that the slave closed
				if (n < 0 && errno != EIO && errno != EINTR &&
					errno != EAGAIN)
				{
					transport_failed = 1;
				}

				break;
			}
		}

		pid_t waited;

		do {
			waited = waitpid(pid, &status, WNOHANG);
		} while (waited < 0 && errno == EINTR);

		if (waited == pid) {
			child_exited = 1;
		}

		else if (waited < 0 && errno != ECHILD) {
			result_set_error(
				result, ERROR_FILE_HANDLE, strerror(errno));

			transport_failed = 1;
			break;
		}
	}

	if (!child_exited) {
		if (transport_failed) {
			kill(-pid, SIGHUP);
		}

		while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
		}
	}

	if (child_exited && show_error && result &&
		result->type == ERROR_OK)
	{
		char message[128];

		if (WIFEXITED(status) && WEXITSTATUS(status) != 0) {
			snprintf(
				message,
				sizeof message,
				"exit: %d",
				WEXITSTATUS(status));

			prompt_init(&editor->status_bar, message, PT_INFO);
		}

		else if (WIFSIGNALED(status)) {
			snprintf(
				message,
				sizeof message,
				"signal: %d",
				WTERMSIG(status));

			prompt_init(&editor->status_bar, message, PT_INFO);
		}
	}

	close(master);

	if (editor->debug_mode) {
		log_write(&editor->log, "editor_open_terminal: SUCCESS");
	}

	mouse_on();
	return EIE_OK;
}


void editor_update_size(Editor* editor)
{
	update_scroll(
		&editor->view,
		editor->cursor.pos,
		editor_cursor_screen_x(editor),
		&editor->tsize);


	if (editor->has_window) {
		window_update_size(&editor->window, &editor->tsize);
	}

	prompt_update_size(&editor->status_bar, editor->tsize);

	if (editor->debug_mode) {
		log_write(&editor->log, "editor_update_size: SUCCESS");
	}
}


// --- SUSPEND ---

/// @details Raise a SIGTSTP after cleaning and
/// restoring the terminal
void editor_suspend(Editor* editor)
{
	if (editor->debug_mode) {
		log_write(&editor->log, "editor_suspend: starting");
	}

	clean_terminal();
	disable_raw_mode();
	mouse_off();

	struct sigaction sa = {0};
	sa.sa_handler = SIG_DFL;

	sigaction(SIGTSTP, &sa, NULL);
	raise(SIGTSTP);

	enable_raw_mode();
	clean_terminal();
	mouse_on();

	update_terminal_size(&editor->tsize);

	editor_update_size(editor);

	editor->suspend = 0;

	if (editor->debug_mode) {
		log_write(&editor->log, "editor_suspend: SUCCESS");
	}
}


// --- CURSOR ---

/// @details The offsets in Editor::view are changed
/// basically in the same way, but there is a caveat
/// regarding the horizontal offset.
///
/// Both are changed by adding or subtracting a number
/// that is likely greater than 1. This creates an effect
/// different what is found in other editors, where, for example,
/// when you hold down the down arrow key in a file, the
/// beginning of the terminal's visible window aligns with
/// the file line where the cursor is positioned.
/// To get an idea of what i'm saying, try navigating
/// vertically through the editor first using your keyboard
/// arrow keys and then using the scroll keybinds
/// (ctrl + up/down by default)
///
/// The caveat regarding the horizontal offset is that
/// I thought it would be interesting to provide some
/// context regarding where the view currently stands,
/// and that this would be more useful for the horizontal
/// one, which I rarely use
void editor_cursor_update(Editor* editor)
{
	size_t text_rows = editor->tsize.rows;

	while (editor->cursor.pos.y >=
		   text_rows + editor->view.row_offset)
	{
		editor->view.row_offset += text_rows;
	}

	while (editor->cursor.pos.y < editor->view.row_offset) {
		if (editor->view.row_offset >= text_rows) {
			editor->view.row_offset -= text_rows;
		}

		else {
			editor->view.row_offset = 0;
		}
	}

	size_t text_cols = (editor->config.line_numbers)
		? editor->tsize.cols -
			get_gutter_width(
				file_num_lines(&editor_get_actual_file(editor)->file))
		: editor->tsize.cols;

	while (editor_cursor_screen_x(editor) >=
		   text_cols + editor->view.col_offset)
	{
		editor->view.col_offset +=
			text_cols - HORIZONTAL_SCROLL_OVERLAP;
	}

	while (editor_cursor_screen_x(editor) < editor->view.col_offset) {
		if (editor->view.col_offset >= text_cols) {
			editor->view.col_offset -=
				text_cols - HORIZONTAL_SCROLL_OVERLAP;
		}

		else {
			editor->view.col_offset = 0;
		}
	}

	editor_sync_cursor(editor);

	if (editor->debug_mode) {
		log_write(&editor->log, "editor_cursor_update: SUCCESS");
	}
}


void editor_cursor_move(Editor* editor, Position pos)
{
	size_t lines =
		file_num_lines(&editor_get_actual_file(editor)->file);

	if (pos.y >= lines) {
		return;
	}

	const Line* line = vector_get(
		&editor_get_actual_file(editor)->file.lines, pos.y);
	size_t line_size = u32string_size(&line->text);

	if (pos.x > line_size) {
		return;
	}

	editor->cursor.pos = pos;
	editor_cursor_update(editor);

	if (editor->debug_mode) {
		log_write(
			&editor->log,
			"editor_cursor_move: moved to (%zu, %zu)",
			pos.x,
			pos.y);
	}
}


/// @brief Clean the editor
///
/// Initially, it was intended to be a function that
/// clears something withing the Editor before switching
/// files, but currently, the "cleanup" process
/// is not very complex.
