#define _POSIX_C_SOURCE 200809L

#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

#ifdef __FreeBSD__
#include <fcntl.h>
#include <stdint.h>
#include <sys/event.h>
#include <sys/time.h>
#endif

#include "editor/editor.h"

static void noop_destroy(void* value)
{
	(void)value;
}

static void fill_file(EditorFile* ef, int marker)
{
	memset(ef, 0, sizeof(*ef));
	ef->internal = marker;
}

#ifdef __FreeBSD__
/// @brief Checks that an atomic save rebinds the kqueue file watcher
///
/// The rename replaces the file's inode. If the file-level watcher is
/// not rebound, later permission changes on the new file are missed.
static int test_editor_file_watcher_refresh(void)
{
	char directory[] = "/tmp/nytor-watch-XXXXXX";
	CHECK(mkdtemp(directory) != NULL);

	char path[256];
	char temp[256];
	CHECK(snprintf(path, sizeof(path), "%s/data.txt", directory) > 0);
	CHECK(
		snprintf(
			temp,
			sizeof(temp),
			"%s/.data.txt.nytor-XXXXXX",
			directory) > 0);

	FILE* stream = fopen(path, "wb");
	CHECK(stream != NULL);
	CHECK(fwrite("old", 1, 3, stream) == 3);
	CHECK(fclose(stream) == 0);

	int queue = kqueue();
	CHECK(queue >= 0);

	EditorFile watched = {0};
	watched.watch_descriptor = -1;
	watched.watch_file_descriptor = -1;
	watched.file.absolute = strdup(path);
	CHECK(watched.file.absolute != NULL);

	editor_file_set_watcher(&watched, path, queue);
	CHECK(watched.watch_descriptor >= 0);
	CHECK(watched.watch_file_descriptor >= 0);

	// Simulate the atomic save: write a temporary and rename it.
	int fd = mkstemp(temp);
	CHECK(fd >= 0);
	CHECK(write(fd, "new", 3) == 3);
	CHECK(close(fd) == 0);
	CHECK(rename(temp, path) == 0);

	editor_file_refresh_file_watcher(&watched, queue);
	CHECK(watched.watch_file_descriptor >= 0);

	// Drain the events queued by the rename itself.
	struct kevent event;
	struct timespec timeout = {0, 0};

	while (kevent(queue, NULL, 0, &event, 1, &timeout) > 0) {
		timeout.tv_sec = 0;
		timeout.tv_nsec = 0;
	}

	CHECK(chmod(path, 0600) == 0);

	int noticed = 0;

	for (int i = 0; i < 4 && !noticed; i++) {
		timeout.tv_sec = 2;
		timeout.tv_nsec = 0;

		int count = kevent(queue, NULL, 0, &event, 1, &timeout);

		if (count <= 0) {
			break;
		}

		if (event.filter == EVFILT_VNODE &&
			event.ident == (uintptr_t)watched.watch_file_descriptor &&
			(event.fflags & NOTE_ATTRIB))
		{
			noticed = 1;
		}
	}

	CHECK(noticed);

	editor_file_del_watcher(&watched, queue);
	close(queue);
	free(watched.file.absolute);

	CHECK(unlink(path) == 0);
	CHECK(rmdir(directory) == 0);

	return 0;
}
#else
static int test_editor_file_watcher_refresh(void)
{
	return 0;
}
#endif

int test_editor_files(void)
{
	Editor editor;
	memset(&editor, 0, sizeof(editor));
	vector_init(&editor.files, sizeof(EditorFile), noop_destroy);

	EditorFile ef;
	for (int i = 0; i < 3; i++) {
		fill_file(&ef, i);
		editor_files_push(&editor, &ef);
	}
	editor.actual_file_index = 2;

	fill_file(&ef, 9);
	editor_files_insert(&editor, 1, &ef);
	CHECK(editor.files.size == 4);
	CHECK(editor.actual_file_index == 3);
	CHECK(editor_get_actual_file(&editor)->internal == 2);

	editor_files_remove_at(&editor, 0);
	CHECK(editor.files.size == 3);
	CHECK(editor.actual_file_index == 2);
	CHECK(editor_get_actual_file(&editor)->internal == 2);

	editor_files_remove_at(&editor, 2);
	CHECK(editor.files.size == 2);
	CHECK(editor.actual_file_index == 1);
	CHECK(editor_get_actual_file(&editor)->internal == 1);

	editor_files_remove_at(&editor, 0);
	CHECK(editor.files.size == 1);
	CHECK(editor.actual_file_index == 0);
	CHECK(editor_get_actual_file(&editor)->internal == 1);

	editor_files_remove_at(&editor, 0);
	CHECK(editor.files.size == 0);
	CHECK(editor.actual_file_index == 0);

	fill_file(&ef, 4);
	editor_files_push(&editor, &ef);
	editor.actual_file_index = 0;
	fill_file(&ef, 7);
	editor_files_insert(&editor, 0, &ef);
	CHECK(editor.actual_file_index == 1);
	CHECK(editor_get_actual_file(&editor)->internal == 4);

	editor_files_free(&editor);

	fill_file(&ef, 11);
	editor_files_insert(&editor, 0, &ef);
	CHECK(editor.files.size == 1);
	CHECK(editor.actual_file_index == 0);
	CHECK(editor_get_actual_file(&editor)->internal == 11);

	editor_files_free(&editor);

	// Atomic saves rename a temporary into place. The resulting
	// moved-into event must not be mistaken for an external change.
	char directory[] = "/tmp/nytor-editor-files-XXXXXX";
	CHECK(mkdtemp(directory) != NULL);

	char path[256];
	CHECK(snprintf(path, sizeof(path), "%s/data.txt", directory) > 0);

	FILE* stream = fopen(path, "wb");
	CHECK(stream != NULL);
	CHECK(fwrite("one", 1, 3, stream) == 3);
	CHECK(fclose(stream) == 0);

	EditorFile watched = {0};
	watched.file.absolute = strdup(path);
	CHECK(watched.file.absolute != NULL);
	editor_file_update_metadata(&watched);

	handle_file_moved_into(&watched);
	CHECK(watched.externally_modified == 0);

	stream = fopen(path, "wb");
	CHECK(stream != NULL);
	CHECK(fwrite("changed", 1, 7, stream) == 7);
	CHECK(fclose(stream) == 0);

	handle_file_moved_into(&watched);
	CHECK(watched.externally_modified == 1);

	free(watched.file.absolute);
	CHECK(unlink(path) == 0);
	CHECK(rmdir(directory) == 0);

	CHECK(test_editor_file_watcher_refresh() == 0);

	return 0;
}