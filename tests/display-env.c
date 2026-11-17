/* Keep graphics drivers out of our XWayland socket, while apps can still use it. */
#include "compositor.h"

struct Report {
	pid_t pid;
	char display[32];
	bool token;
};

static int
report(int fd, pid_t terminate)
{
	const char *display = getenv("DISPLAY");
	struct Report result = {.pid = getpid(), .token = getenv("XDG_ACTIVATION_TOKEN") != NULL};
#ifdef XWAYLAND
	xcb_connection_t *connection;
	xcb_get_input_focus_reply_t *reply;
#endif
	alarm(10);
#ifdef XWAYLAND
	if (display && getenv("VWL_TEST_X11_CONNECT")) {
		connection = xcb_connect(display, NULL);
		assert(!xcb_connection_has_error(connection));
		/* Require a reply, so a successful socket connect alone cannot pass. */
		reply = xcb_get_input_focus_reply(connection, xcb_get_input_focus(connection), NULL);
		assert(reply);
		free(reply);
		assert(!xcb_connection_has_error(connection));
		xcb_disconnect(connection);
	}
#endif
	snprintf(result.display, sizeof(result.display), "%s", display ? display : "unset");
	assert(getenv("WAYLAND_DISPLAY"));
	assert(write(fd, &result, sizeof(result)) == sizeof(result));
	if (terminate)
		assert(kill(terminate, SIGTERM) == 0);
	return 0;
}

static void
expect_report(int fd, bool token)
{
	struct Report result;
	int status;
	receive(fd, &result, sizeof(result));
	assert(!getenv("DISPLAY"));
#ifdef XWAYLAND
	assert(xwayland);
	assert(!strcmp(result.display, xwayland->display_name));
#else
	assert(!strcmp(result.display, "unset"));
#endif
	assert(result.token == token);
	assert(waitpid(result.pid, &status, 0) == result.pid);
	assert(WIFEXITED(status) && WEXITSTATUS(status) == 0);
}

int
main(int argc, char **argv)
{
	char runtime[] = "/tmp/vwl-display-env-XXXXXX";
	char fd_arg[32], command[256];
	const char *args[] = {"/proc/self/exe", "--report", fd_arg, "0", NULL};
	int sockets[2], saved_stdout;

	if (argc == 4 && !strcmp(argv[1], "--report"))
		return report(atoi(argv[2]), (pid_t)atoi(argv[3]));

	alarm(30);
	assert(socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) == 0);
	snprintf(fd_arg, sizeof(fd_arg), "%d", sockets[1]);
	assert(mkdtemp(runtime));
	assert(setenv("XDG_RUNTIME_DIR", runtime, 1) == 0);
	assert(setenv("WLR_BACKENDS", "headless", 1) == 0);
	assert(setenv("WLR_HEADLESS_OUTPUTS", "1", 1) == 0);
	assert(setenv("WLR_RENDERER", "pixman", 1) == 0);
	assert(setenv("DISPLAY", ":inherited-parent", 1) == 0);
	assert(unsetenv("XDG_ACTIVATION_TOKEN") == 0);
	log_level = WLR_ERROR;
	setup();
	/* A later GPU hotplug must not let NVIDIA connect to our lazy X server. */
	assert(!getenv("DISPLAY"));
	signal(SIGCHLD, SIG_DFL);

	/* The real startup path must export DISPLAY before it execs the script. */
	saved_stdout = dup(STDOUT_FILENO);
	assert(saved_stdout >= 0);
	snprintf(command, sizeof(command), "/proc/%ld/exe --report %s %ld", (long)getpid(), fd_arg, (long)getpid());
	run(command);
	assert(dup2(saved_stdout, STDOUT_FILENO) == STDOUT_FILENO);
	close(saved_stdout);
	expect_report(sockets[0], false);
	child_pid = -1;

	/* Exercise both keyboard launch paths and the shell command used by IPC. */
	assert(spawn_argv(args) > 0);
	expect_report(sockets[0], false);
	assert(spawnrules_spawn_on_workspace_argv(1, args) == 0);
	expect_report(sockets[0], true);
	snprintf(command, sizeof(command), "exec /proc/%ld/exe --report %s 0", (long)getpid(), fd_arg);
	assert(ipc_spawn_on_workspace(1, command) == 0);
	expect_report(sockets[0], true);

	close(sockets[0]);
	close(sockets[1]);
	test_cleanup(runtime);
	puts("display-env: vwl keeps DISPLAY unset; startup, keyboard and workspace apps receive its X11 address");
	return 0;
}
