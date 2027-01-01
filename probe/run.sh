#!/bin/bash
# A process that was ended and waited for: does the system still know of it, and for how long?
sw_vers -productVersion; uname -m
cat > /tmp/ended.cpp <<'C'
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/sysctl.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>
static unsigned long long Start(pid_t pid) {
	int name[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PID, pid}; struct kinfo_proc info; size_t size = sizeof(info);
	if (sysctl(name, 4, &info, &size, nullptr, 0) != 0 || size < sizeof(info)) return 0;
	return info.kp_proc.p_starttime.tv_sec * 1000000ull + info.kp_proc.p_starttime.tv_usec; }
static double Now() { struct timeval t; gettimeofday(&t, nullptr); return t.tv_sec * 1000.0 + t.tv_usec / 1000.0; }
static void Handle(int) {}
int main() {
	for (int kind = 0; kind < 3; kind++) {
		struct sigaction action; memset(&action, 0, sizeof(action)); action.sa_handler = kind == 0 ? SIG_DFL : Handle; action.sa_flags = kind == 1 ? SA_RESTART : 0;
		sigaction(SIGCHLD, &action, nullptr);
		int interrupted = 0, still = 0, other = 0; double longest = 0;
		for (int i = 0; i < 2000; i++) {
			pid_t child = fork(); if (child == 0) for (;;) pause();
			if (Start(child) == 0) other++;
			kill(child, SIGKILL);
			pid_t ended = waitpid(child, nullptr, 0);
			if (ended == -1 && errno == EINTR) { interrupted++; while (waitpid(child, nullptr, 0) == -1 && errno == EINTR) ; }
			double from = Now(); bool there = false;
			while (Start(child) != 0 && Now() < from + 5000) { there = true; usleep(50); }
			if (there) { still++; if (Now() - from > longest) longest = Now() - from; }
		}
		printf("%s: %d of 2000 waits interrupted, %d processes still there after the wait, the longest for %.3f ms, %d not there at first\n", kind == 0 ? "no handler" : kind == 1 ? "a handler with SA_RESTART" : "a handler without it", interrupted, still, longest, other); fflush(stdout);
	} }
C
clang++ -std=c++17 -O1 /tmp/ended.cpp -o /tmp/ended && { echo "== alone"; /tmp/ended; echo "== on a busy computer"; for i in $(seq $(( $(sysctl -n hw.ncpu) * 2 ))); do (while :; do :; done) & done; /tmp/ended; kill $(jobs -p); }
echo "=== end"
