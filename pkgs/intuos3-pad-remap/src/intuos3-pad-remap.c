#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include <signal.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

#define DEFAULT_DEVICE_NAME "Wacom Intuos3 6x8 Pad"
#define EVENT_STEP_DELAY_MS 5
#define HOTPLUG_POLL_SEC 2
#define MAX_COMBO_MODS 8
#define TOKEN_MAX 64

enum action_type {
	ACTION_NONE,
	ACTION_HOLD,
	ACTION_COMBO,
};

struct button_action {
	enum action_type type;
	uint16_t key;
	uint16_t mods[MAX_COMBO_MODS];
	size_t mod_count;
};

struct strip_config {
	bool enabled;
	uint16_t modifier;
};

struct config {
	char device[256];
	struct button_action buttons[8];
	struct strip_config left_strip;
	struct strip_config right_strip;
};

struct held_state {
	uint8_t key_counts[KEY_CNT];
	bool button_down[8];
};

struct touch_strip {
	int prev_pos;
	int accum;
};

struct key_name {
	const char *name;
	uint16_t code;
};

static const struct key_name key_names[] = {
	{"A", KEY_A}, {"B", KEY_B}, {"C", KEY_C}, {"D", KEY_D},
	{"E", KEY_E}, {"F", KEY_F}, {"G", KEY_G}, {"H", KEY_H},
	{"I", KEY_I}, {"J", KEY_J}, {"K", KEY_K}, {"L", KEY_L},
	{"M", KEY_M}, {"N", KEY_N}, {"O", KEY_O}, {"P", KEY_P},
	{"Q", KEY_Q}, {"R", KEY_R}, {"S", KEY_S}, {"T", KEY_T},
	{"U", KEY_U}, {"V", KEY_V}, {"W", KEY_W}, {"X", KEY_X},
	{"Y", KEY_Y}, {"Z", KEY_Z},
	{"0", KEY_0}, {"1", KEY_1}, {"2", KEY_2}, {"3", KEY_3}, {"4", KEY_4},
	{"5", KEY_5}, {"6", KEY_6}, {"7", KEY_7}, {"8", KEY_8}, {"9", KEY_9},
	{"F1", KEY_F1}, {"F2", KEY_F2}, {"F3", KEY_F3}, {"F4", KEY_F4},
	{"F5", KEY_F5}, {"F6", KEY_F6}, {"F7", KEY_F7}, {"F8", KEY_F8},
	{"F9", KEY_F9}, {"F10", KEY_F10}, {"F11", KEY_F11}, {"F12", KEY_F12},
	{"SPACE", KEY_SPACE},
	{"ENTER", KEY_ENTER},
	{"TAB", KEY_TAB},
	{"ESC", KEY_ESC},
	{"BACKSPACE", KEY_BACKSPACE},
	{"DELETE", KEY_DELETE},
	{"UP", KEY_UP},
	{"DOWN", KEY_DOWN},
	{"LEFT", KEY_LEFT},
	{"RIGHT", KEY_RIGHT},
	{"HOME", KEY_HOME},
	{"END", KEY_END},
	{"PAGEUP", KEY_PAGEUP},
	{"PAGEDOWN", KEY_PAGEDOWN},
	{"MINUS", KEY_MINUS},
	{"EQUAL", KEY_EQUAL},
	{"LEFTBRACE", KEY_LEFTBRACE},
	{"RIGHTBRACE", KEY_RIGHTBRACE},
	{"SEMICOLON", KEY_SEMICOLON},
	{"APOSTROPHE", KEY_APOSTROPHE},
	{"GRAVE", KEY_GRAVE},
	{"BACKSLASH", KEY_BACKSLASH},
	{"COMMA", KEY_COMMA},
	{"DOT", KEY_DOT},
	{"SLASH", KEY_SLASH},
	{"LEFTCTRL", KEY_LEFTCTRL},
	{"CTRL", KEY_LEFTCTRL},
	{"RIGHTSHIFT", KEY_RIGHTSHIFT},
	{"LEFTSHIFT", KEY_LEFTSHIFT},
	{"SHIFT", KEY_LEFTSHIFT},
	{"LEFTALT", KEY_LEFTALT},
	{"ALT", KEY_LEFTALT},
	{"LEFTMETA", KEY_LEFTMETA},
	{"SUPER", KEY_LEFTMETA},
	{"META", KEY_LEFTMETA},
	{"RIGHTMETA", KEY_RIGHTMETA},
};

static volatile sig_atomic_t stop_requested = 0;

static void handle_signal(int sig) {
	(void)sig;
	stop_requested = 1;
}

static void install_signal_handlers(void) {
	struct sigaction sa;
	memset(&sa, 0, sizeof(sa));
	sa.sa_handler = handle_signal;
	sigaction(SIGINT, &sa, NULL);
	sigaction(SIGTERM, &sa, NULL);
}

static void sleep_ms(long ms) {
	struct timespec ts = {
		.tv_sec = ms / 1000,
		.tv_nsec = (ms % 1000) * 1000000L,
	};
	nanosleep(&ts, NULL);
}

static void emit_event(int fd, uint16_t type, uint16_t code, int32_t value) {
	struct input_event ev;
	memset(&ev, 0, sizeof(ev));
	ev.type = type;
	ev.code = code;
	ev.value = value;

	ssize_t written;
	do {
		written = write(fd, &ev, sizeof(ev));
	} while (written < 0 && errno == EINTR);
}

static void emit_syn(int fd) {
	emit_event(fd, EV_SYN, SYN_REPORT, 0);
}

static void emit_key(int fd, uint16_t code, int32_t value) {
	emit_event(fd, EV_KEY, code, value);
	emit_syn(fd);
}

static void emit_combo(int fd, const uint16_t *mods, size_t mod_count, uint16_t key) {
	for (size_t i = 0; i < mod_count; i++) {
		emit_key(fd, mods[i], 1);
		sleep_ms(EVENT_STEP_DELAY_MS);
	}

	emit_key(fd, key, 1);
	sleep_ms(EVENT_STEP_DELAY_MS);
	emit_key(fd, key, 0);

	for (size_t i = mod_count; i > 0; i--) {
		sleep_ms(EVENT_STEP_DELAY_MS);
		emit_key(fd, mods[i - 1], 0);
	}
}

static void emit_wheel(int fd, int32_t delta, uint16_t modifier) {
	if (modifier) {
		emit_key(fd, modifier, 1);
		sleep_ms(EVENT_STEP_DELAY_MS);
	}

	emit_event(fd, EV_REL, REL_WHEEL, delta);
	emit_syn(fd);

	if (modifier) {
		sleep_ms(EVENT_STEP_DELAY_MS);
		emit_key(fd, modifier, 0);
	}
}

static void acquire_held_key(int fd, struct held_state *held, uint16_t key) {
	if (key >= KEY_CNT) {
		return;
	}
	if (held->key_counts[key] == 0) {
		emit_key(fd, key, 1);
	}
	held->key_counts[key]++;
}

static void release_held_key(int fd, struct held_state *held, uint16_t key) {
	if (key >= KEY_CNT || held->key_counts[key] == 0) {
		return;
	}
	held->key_counts[key]--;
	if (held->key_counts[key] == 0) {
		emit_key(fd, key, 0);
	}
}

static void release_all_held_keys(int fd, struct held_state *held) {
	for (size_t key = 0; key < KEY_CNT; key++) {
		if (held->key_counts[key] > 0) {
			emit_key(fd, (uint16_t)key, 0);
			held->key_counts[key] = 0;
		}
	}
	memset(held->button_down, 0, sizeof(held->button_down));
}

static void reset_strip(struct touch_strip *strip) {
	strip->prev_pos = -1;
	strip->accum = 0;
}

static void handle_strip(int fd, struct touch_strip *strip, int32_t value, const struct strip_config *binding) {
	if (!binding->enabled) {
		return;
	}
	if (value <= 0) {
		reset_strip(strip);
		return;
	}

	/* Intuos3 strips report a 13-bit sensor bitmask (bit 0 = top, bit 12 = bottom).
	 * Averaging lowest and highest set bits gives a 0..24 half-step position. */
	unsigned int mask = (unsigned int)value;
	int pos = __builtin_ctz(mask) + (31 - __builtin_clz(mask));

	if (strip->prev_pos >= 0) {
		strip->accum += pos - strip->prev_pos;

		while (strip->accum <= -2) {
			emit_wheel(fd, 1, binding->modifier);
			strip->accum += 2;
		}
		while (strip->accum >= 2) {
			emit_wheel(fd, -1, binding->modifier);
			strip->accum -= 2;
		}
	}

	strip->prev_pos = pos;
}

static void handle_pad_button(int uinput_fd, const struct config *cfg, struct held_state *held,
			      uint16_t code, int32_t value) {
	if (code < BTN_0 || code > BTN_7) {
		return;
	}
	size_t index = (size_t)(code - BTN_0);
	const struct button_action *action = &cfg->buttons[index];

	if (action->type == ACTION_NONE) {
		return;
	}

	if (action->type == ACTION_HOLD) {
		if (value == 1) {
			if (held->button_down[index]) {
				return;
			}
			held->button_down[index] = true;
			acquire_held_key(uinput_fd, held, action->key);
		} else if (value == 0) {
			if (!held->button_down[index]) {
				return;
			}
			held->button_down[index] = false;
			release_held_key(uinput_fd, held, action->key);
		}
		return;
	}

	if (value == 1) {
		emit_combo(uinput_fd, action->mods, action->mod_count, action->key);
	}
}

static char *trim_whitespace(char *text) {
	while (isspace((unsigned char)*text)) {
		text++;
	}
	size_t len = strlen(text);
	while (len > 0 && isspace((unsigned char)text[len - 1])) {
		text[--len] = '\0';
	}
	return text;
}

static bool uppercase_token(const char *src, char *dst, size_t dst_size) {
	size_t len = strlen(src);
	if (len == 0 || len >= dst_size) {
		return false;
	}
	for (size_t i = 0; i <= len; i++) {
		dst[i] = (char)toupper((unsigned char)src[i]);
	}
	return true;
}

static bool lookup_key(const char *name, uint16_t *code) {
	char token[TOKEN_MAX];
	if (!uppercase_token(name, token, sizeof(token))) {
		return false;
	}

	const char *lookup = token;
	if (strncmp(lookup, "KEY_", 4) == 0) {
		lookup += 4;
	}

	for (size_t i = 0; i < sizeof(key_names) / sizeof(key_names[0]); i++) {
		if (strcmp(key_names[i].name, lookup) == 0) {
			*code = key_names[i].code;
			return true;
		}
	}
	return false;
}

static bool lookup_modifier(const char *name, uint16_t *code) {
	char token[TOKEN_MAX];
	if (!uppercase_token(name, token, sizeof(token))) {
		return false;
	}

	const char *lookup = token;
	if (strncmp(lookup, "KEY_", 4) == 0) {
		lookup += 4;
	}

	if (strcmp(lookup, "CTRL") == 0 || strcmp(lookup, "LEFTCTRL") == 0) {
		*code = KEY_LEFTCTRL;
		return true;
	}
	if (strcmp(lookup, "SHIFT") == 0 || strcmp(lookup, "LEFTSHIFT") == 0) {
		*code = KEY_LEFTSHIFT;
		return true;
	}
	if (strcmp(lookup, "ALT") == 0 || strcmp(lookup, "LEFTALT") == 0) {
		*code = KEY_LEFTALT;
		return true;
	}
	if (strcmp(lookup, "SUPER") == 0 || strcmp(lookup, "META") == 0 ||
	    strcmp(lookup, "LEFTMETA") == 0) {
		*code = KEY_LEFTMETA;
		return true;
	}
	return false;
}

static bool report_config_error(unsigned long line_no, const char *fmt, ...) {
	va_list args;
	fprintf(stderr, "intuos3-pad-remap: config line %lu: ", line_no);
	va_start(args, fmt);
	vfprintf(stderr, fmt, args);
	va_end(args);
	fputc('\n', stderr);
	return false;
}

static bool parse_button_action(const char *value, struct button_action *action,
				unsigned long line_no) {
	char work[256];
	if (strlen(value) >= sizeof(work)) {
		return report_config_error(line_no, "action is too long");
	}
	strcpy(work, value);

	memset(action, 0, sizeof(*action));
	action->type = ACTION_NONE;

	if (strcasecmp(work, "none") == 0) {
		return true;
	}

	if (strncasecmp(work, "hold:", 5) == 0) {
		char *key_name = trim_whitespace(work + 5);
		uint16_t key;
		if (*key_name == '\0') {
			return report_config_error(line_no, "hold action is missing a key");
		}
		if (!lookup_key(key_name, &key)) {
			return report_config_error(line_no, "unknown key name '%s'", key_name);
		}
		action->type = ACTION_HOLD;
		action->key = key;
		return true;
	}

	char *cursor = work;
	uint16_t key = 0;
	for (;;) {
		char *plus = strchr(cursor, '+');
		if (plus) {
			*plus = '\0';
		}
		char *token = trim_whitespace(cursor);
		if (*token == '\0') {
			return report_config_error(line_no, "invalid action '%s'", value);
		}

		if (!plus) {
			if (!lookup_key(token, &key)) {
				return report_config_error(line_no, "unknown key name '%s'", token);
			}
			break;
		}

		uint16_t modifier;
		if (!lookup_modifier(token, &modifier)) {
			return report_config_error(line_no, "invalid modifier '%s'", token);
		}

		bool duplicate = false;
		for (size_t i = 0; i < action->mod_count; i++) {
			if (action->mods[i] == modifier) {
				duplicate = true;
				break;
			}
		}
		if (!duplicate) {
			if (action->mod_count >= MAX_COMBO_MODS) {
				return report_config_error(line_no, "too many modifiers");
			}
			action->mods[action->mod_count++] = modifier;
		}

		cursor = plus + 1;
	}

	action->type = ACTION_COMBO;
	action->key = key;
	return true;
}

static bool parse_strip_config(const char *value, struct strip_config *strip,
			       unsigned long line_no) {
	memset(strip, 0, sizeof(*strip));

	if (strcasecmp(value, "none") == 0) {
		return true;
	}
	if (strcasecmp(value, "wheel") == 0) {
		strip->enabled = true;
		return true;
	}
	if (strcasecmp(value, "ctrl+wheel") == 0) {
		strip->enabled = true;
		strip->modifier = KEY_LEFTCTRL;
		return true;
	}
	if (strcasecmp(value, "shift+wheel") == 0) {
		strip->enabled = true;
		strip->modifier = KEY_LEFTSHIFT;
		return true;
	}
	return report_config_error(line_no, "invalid strip action '%s'", value);
}

static void init_config(struct config *cfg) {
	memset(cfg, 0, sizeof(*cfg));
	snprintf(cfg->device, sizeof(cfg->device), "%s", DEFAULT_DEVICE_NAME);
}

static bool load_config(const char *path, struct config *cfg) {
	FILE *file = fopen(path, "r");
	if (!file) {
		fprintf(stderr, "intuos3-pad-remap: cannot open config '%s': %s\n",
			path, strerror(errno));
		return false;
	}

	char *line = NULL;
	size_t capacity = 0;
	unsigned long line_no = 0;
	bool ok = true;

	while (getline(&line, &capacity, file) != -1) {
		line_no++;

		char *comment = strchr(line, '#');
		if (comment) {
			*comment = '\0';
		}

		char *text = trim_whitespace(line);
		if (*text == '\0') {
			continue;
		}

		char *equals = strchr(text, '=');
		if (!equals) {
			ok = report_config_error(line_no, "expected 'key = value'");
			break;
		}
		*equals = '\0';
		char *key = trim_whitespace(text);
		char *value = trim_whitespace(equals + 1);

		if (*key == '\0') {
			ok = report_config_error(line_no, "missing key before '='");
			break;
		}
		if (*value == '\0') {
			ok = report_config_error(line_no, "missing value for '%s'", key);
			break;
		}

		if (strcasecmp(key, "device") == 0) {
			if (strlen(value) >= sizeof(cfg->device)) {
				ok = report_config_error(line_no, "device name is too long");
				break;
			}
			strcpy(cfg->device, value);
		} else if (strncasecmp(key, "btn", 3) == 0 && key[3] >= '0' && key[3] <= '7' &&
			   key[4] == '\0') {
			size_t index = (size_t)(key[3] - '0');
			if (!parse_button_action(value, &cfg->buttons[index], line_no)) {
				ok = false;
				break;
			}
		} else if (strcasecmp(key, "left_strip") == 0) {
			if (!parse_strip_config(value, &cfg->left_strip, line_no)) {
				ok = false;
				break;
			}
		} else if (strcasecmp(key, "right_strip") == 0) {
			if (!parse_strip_config(value, &cfg->right_strip, line_no)) {
				ok = false;
				break;
			}
		} else {
			ok = report_config_error(line_no, "unknown key '%s'", key);
			break;
		}
	}

	if (ok && ferror(file)) {
		fprintf(stderr, "intuos3-pad-remap: error reading config '%s'\n", path);
		ok = false;
	}

	free(line);
	fclose(file);
	return ok;
}

static void mark_configured_keybits(uint8_t keybits[KEY_CNT], const struct config *cfg) {
	for (size_t i = 0; i < 8; i++) {
		const struct button_action *action = &cfg->buttons[i];
		if (action->type == ACTION_NONE) {
			continue;
		}
		if (action->key < KEY_CNT) {
			keybits[action->key] = 1;
		}
		for (size_t j = 0; j < action->mod_count; j++) {
			if (action->mods[j] < KEY_CNT) {
				keybits[action->mods[j]] = 1;
			}
		}
	}
	if (cfg->left_strip.enabled && cfg->left_strip.modifier != 0 &&
	    cfg->left_strip.modifier < KEY_CNT) {
		keybits[cfg->left_strip.modifier] = 1;
	}
	if (cfg->right_strip.enabled && cfg->right_strip.modifier != 0 &&
	    cfg->right_strip.modifier < KEY_CNT) {
		keybits[cfg->right_strip.modifier] = 1;
	}
}

static int create_uinput_device(const struct config *cfg) {
	int fd = open("/dev/uinput", O_WRONLY | O_NONBLOCK | O_CLOEXEC);
	if (fd < 0) {
		perror("open /dev/uinput");
		return -1;
	}

	if (ioctl(fd, UI_SET_EVBIT, EV_KEY) < 0 || ioctl(fd, UI_SET_EVBIT, EV_REL) < 0) {
		perror("ioctl UI_SET_EVBIT");
		close(fd);
		return -1;
	}

	uint8_t keybits[KEY_CNT];
	memset(keybits, 0, sizeof(keybits));

	/* Register the standard keyboard range so udev classifies this virtual device as
	 * ID_INPUT_KEYBOARD=1 (needed for multi-modifier combos like Super+Alt+T). */
	for (int k = KEY_ESC; k <= KEY_F12; k++) {
		keybits[k] = 1;
	}

	/* libinput requires at least one pointer button alongside REL_WHEEL
	 * to classify the virtual device as a pointer capable of wheel scrolling. */
	static const uint16_t required_keys[] = {
		KEY_LEFTMETA,
		KEY_RIGHTMETA,
		KEY_UP,
		KEY_DOWN,
		KEY_LEFT,
		KEY_RIGHT,
		KEY_HOME,
		KEY_END,
		KEY_PAGEUP,
		KEY_PAGEDOWN,
		KEY_DELETE,
		BTN_LEFT,
	};
	for (size_t i = 0; i < sizeof(required_keys) / sizeof(required_keys[0]); i++) {
		keybits[required_keys[i]] = 1;
	}
	mark_configured_keybits(keybits, cfg);

	for (int k = 0; k < KEY_CNT; k++) {
		if (keybits[k] && ioctl(fd, UI_SET_KEYBIT, k) < 0) {
			perror("ioctl UI_SET_KEYBIT");
			close(fd);
			return -1;
		}
	}

	if (ioctl(fd, UI_SET_RELBIT, REL_WHEEL) < 0) {
		perror("ioctl UI_SET_RELBIT");
		close(fd);
		return -1;
	}

	struct uinput_setup usetup;
	memset(&usetup, 0, sizeof(usetup));
	usetup.id.bustype = BUS_VIRTUAL;
	snprintf(usetup.name, sizeof(usetup.name), "intuos3-pad-remap");

	if (ioctl(fd, UI_DEV_SETUP, &usetup) < 0 || ioctl(fd, UI_DEV_CREATE) < 0) {
		perror("ioctl UI_DEV_CREATE");
		close(fd);
		return -1;
	}

	return fd;
}

static int open_target_device(const char *target_name) {
	DIR *dir = opendir("/dev/input");
	if (!dir) {
		return -1;
	}

	struct dirent *entry;
	while ((entry = readdir(dir)) != NULL) {
		if (strncmp(entry->d_name, "event", 5) != 0) {
			continue;
		}

		char path[300];
		int len = snprintf(path, sizeof(path), "/dev/input/%s", entry->d_name);
		if (len < 0 || (size_t)len >= sizeof(path)) {
			continue;
		}

		int fd = open(path, O_RDONLY | O_CLOEXEC);
		if (fd < 0) {
			continue;
		}

		char name[256];
		memset(name, 0, sizeof(name));
		if (ioctl(fd, EVIOCGNAME(sizeof(name) - 1), name) >= 0 &&
		    strcmp(name, target_name) == 0) {
			closedir(dir);
			return fd;
		}

		close(fd);
	}

	closedir(dir);
	return -1;
}

static void process_device(int ev_fd, int uinput_fd, const struct config *cfg) {
	struct held_state held;
	memset(&held, 0, sizeof(held));
	struct touch_strip left_strip;
	struct touch_strip right_strip;
	reset_strip(&left_strip);
	reset_strip(&right_strip);

	while (!stop_requested) {
		struct input_event ev;
		ssize_t n = read(ev_fd, &ev, sizeof(ev));
		if (n < 0) {
			if (errno == EINTR) {
				continue;
			}
			break;
		}
		if (n != (ssize_t)sizeof(ev)) {
			break;
		}

		if (ev.type == EV_KEY) {
			handle_pad_button(uinput_fd, cfg, &held, ev.code, ev.value);
		} else if (ev.type == EV_ABS) {
			if (ev.code == ABS_RX) {
				handle_strip(uinput_fd, &left_strip, ev.value, &cfg->left_strip);
			} else if (ev.code == ABS_RY) {
				handle_strip(uinput_fd, &right_strip, ev.value, &cfg->right_strip);
			}
		}
	}

	release_all_held_keys(uinput_fd, &held);
}

static void print_usage(FILE *stream) {
	fprintf(stream,
		"Usage: intuos3-pad-remap -c <config-path> [--check] [DEVICE_NAME]\n"
		"  -c <config-path>  Config file with key = value lines (required)\n"
		"  --check           Validate config and exit\n"
		"  -h, --help        Show this help\n");
}

int main(int argc, char **argv) {
	const char *config_path = NULL;
	const char *device_override = NULL;
	bool check_only = false;

	for (int i = 1; i < argc; i++) {
		const char *arg = argv[i];
		if (strcmp(arg, "-h") == 0 || strcmp(arg, "--help") == 0) {
			print_usage(stdout);
			return EXIT_SUCCESS;
		}
		if (strcmp(arg, "--check") == 0) {
			check_only = true;
		} else if (strcmp(arg, "-c") == 0) {
			if (i + 1 >= argc) {
				fprintf(stderr, "intuos3-pad-remap: -c requires a path\n");
				print_usage(stderr);
				return 2;
			}
			config_path = argv[++i];
		} else if (arg[0] == '-') {
			fprintf(stderr, "intuos3-pad-remap: unknown option '%s'\n", arg);
			print_usage(stderr);
			return 2;
		} else if (device_override == NULL) {
			device_override = arg;
		} else {
			fprintf(stderr, "intuos3-pad-remap: unexpected argument '%s'\n", arg);
			print_usage(stderr);
			return 2;
		}
	}

	if (!config_path) {
		print_usage(stderr);
		return 2;
	}

	struct config cfg;
	init_config(&cfg);
	if (!load_config(config_path, &cfg)) {
		// EX_CONFIG (78) distinguishes invalid config from transient runtime errors.
		return 78;
	}

	if (device_override) {
		if (strlen(device_override) >= sizeof(cfg.device)) {
			fprintf(stderr, "intuos3-pad-remap: device name too long\n");
			return EXIT_FAILURE;
		}
		strcpy(cfg.device, device_override);
	}

	if (check_only) {
		return EXIT_SUCCESS;
	}

	install_signal_handlers();

	int uinput_fd = create_uinput_device(&cfg);
	if (uinput_fd < 0) {
		return EXIT_FAILURE;
	}

	while (!stop_requested) {
		int ev_fd = open_target_device(cfg.device);
		if (ev_fd < 0) {
			sleep_ms(HOTPLUG_POLL_SEC * 1000L);
			continue;
		}

		if (ioctl(ev_fd, EVIOCGRAB, 1) < 0) {
			perror("ioctl EVIOCGRAB");
			close(ev_fd);
			sleep_ms(HOTPLUG_POLL_SEC * 1000L);
			continue;
		}

		process_device(ev_fd, uinput_fd, &cfg);

		ioctl(ev_fd, EVIOCGRAB, 0);
		close(ev_fd);

		if (!stop_requested) {
			sleep_ms(HOTPLUG_POLL_SEC * 1000L);
		}
	}

	ioctl(uinput_fd, UI_DEV_DESTROY);
	close(uinput_fd);
	return EXIT_SUCCESS;
}
