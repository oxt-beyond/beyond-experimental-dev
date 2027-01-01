/* Starts the engine beside it with the system's watchers, and keeps what the caller wants to insert into it.
   (A script could not: macOS takes DYLD_INSERT_LIBRARIES from what its own shells get.) Built with ENGINE, FOLDER, NAME
   and WATCHER, or with THREADS */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
int main(int argc, char **argv)
{
	char text[8192];
#ifndef THREADS
	const char *more = getenv("DYLD_INSERT_LIBRARIES");
	snprintf(text, sizeof(text), "%s%s%s", WATCHER, more ? ":" : "", more ? more : "");
	setenv("DYLD_INSERT_LIBRARIES", text, 1);
	setenv("NSZombieEnabled", "YES", 1); setenv("MallocScribble", "1", 1); setenv("MallocPreScribble", "1", 1);
	snprintf(text, sizeof(text), "%s/%s.%d.txt", FOLDER, NAME, getpid());
	int file = open(text, O_WRONLY | O_CREAT | O_APPEND, 0644);
	if (file >= 0) dup2(file, 2);
#else
	setenv("DYLD_FALLBACK_FRAMEWORK_PATH", "/System/Library/Frameworks", 1);
	snprintf(text, sizeof(text), "halt_on_error=0:exitcode=0:second_deadlock_stack=1:history_size=4:log_path=%s/tsan", FOLDER);
	setenv("TSAN_OPTIONS", text, 1);
#endif
	argv[0] = (char *)ENGINE;
	execv(ENGINE, argv);
	perror(ENGINE);
	return 127;
}
