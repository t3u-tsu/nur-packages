#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifndef RC_BASENAME
#define RC_BASENAME "brdcp750cnrc"
#endif

struct option_map {
	const char *flag;
	const char *key;
};

static const struct option_map option_table[] = {
	{ "-md", "Media" },
	{ "-reso", "RResolution" },
	{ "-bidir", "BiDirPrint" },
	{ "-mirro", "MirrorPrint" },
	{ "-pt", "PaperType" },
	{ "-thick", "PaperThick" },
	{ "-feed", "PaperSource" },
	{ "-copy", "Copies" },
	{ "-corm", "ColorOrMono" },
	{ "-collate", "Collate" },
	{ "-doc", "Document" },
	{ "-cm", "ColorMatch" },
	{ "-ht", "HalfTone" },
	{ "-ce", "ColorEnhance" },
	{ "-sd", "SlowDrying" },
	{ "-brit", "Brightness" },
	{ "-cont", "Contrast" },
	{ "-red", "RedKey" },
	{ "-green", "GreenKey" },
	{ "-blue", "BlueKey" },
};

static const char *lookup_key(const char *flag) {
	for (size_t i = 0; i < sizeof(option_table) / sizeof(option_table[0]); i++) {
		if (strcmp(option_table[i].flag, flag) == 0) {
			return option_table[i].key;
		}
	}
	return NULL;
}

static bool has_line_break(const char *s) {
	for (; *s != '\0'; s++) {
		if (*s == '\n' || *s == '\r') {
			return true;
		}
	}
	return false;
}

int main(int argc, char **argv) {
	if (argc < 2) {
		return 0;
	}

	const char *key = lookup_key(argv[1]);
	if (key == NULL) {
		return 0;
	}

	if (argc < 3 || has_line_break(argv[2])) {
		fprintf(stderr, "brprintconf: invalid value for %s\n", argv[1]);
		return 1;
	}
	const char *val = argv[2];

	const char *inf_dir = getenv("BR_JOB_INF");
	if (inf_dir == NULL || inf_dir[0] == '\0') {
		fprintf(stderr, "brprintconf: BR_JOB_INF is not set\n");
		return 1;
	}

	size_t rc_len = strlen(inf_dir) + 1 + strlen(RC_BASENAME) + 1;
	char *rc_path = malloc(rc_len);
	size_t tmp_len = strlen(inf_dir) + sizeof("/.brprintconf.XXXXXX");
	char *tmp_path = malloc(tmp_len);
	if (rc_path == NULL || tmp_path == NULL) {
		free(rc_path);
		free(tmp_path);
		return 1;
	}
	snprintf(rc_path, rc_len, "%s/%s", inf_dir, RC_BASENAME);
	snprintf(tmp_path, tmp_len, "%s/.brprintconf.XXXXXX", inf_dir);

	FILE *in = fopen(rc_path, "r");
	if (in == NULL) {
		perror("brprintconf: fopen");
		free(rc_path);
		free(tmp_path);
		return 1;
	}

	int tmp_fd = mkstemp(tmp_path);
	if (tmp_fd < 0) {
		perror("brprintconf: mkstemp");
		fclose(in);
		free(rc_path);
		free(tmp_path);
		return 1;
	}

	FILE *out = fdopen(tmp_fd, "w");
	if (out == NULL) {
		perror("brprintconf: fdopen");
		close(tmp_fd);
		unlink(tmp_path);
		fclose(in);
		free(rc_path);
		free(tmp_path);
		return 1;
	}

	size_t key_len = strlen(key);
	char *line = NULL;
	size_t cap = 0;
	ssize_t nread;
	bool write_ok = true;

	while ((nread = getline(&line, &cap, in)) != -1) {
		if ((size_t)nread > key_len && strncmp(line, key, key_len) == 0 && line[key_len] == '=') {
			if (fprintf(out, "%s=%s\n", key, val) < 0) {
				write_ok = false;
				break;
			}
		} else if (fwrite(line, 1, (size_t)nread, out) != (size_t)nread) {
			write_ok = false;
			break;
		}
	}
	if (ferror(in)) {
		write_ok = false;
	}

	free(line);
	fclose(in);
	if (fclose(out) != 0) {
		write_ok = false;
	}

	int status = 0;
	if (!write_ok || rename(tmp_path, rc_path) != 0) {
		if (write_ok) {
			perror("brprintconf: rename");
		}
		unlink(tmp_path);
		status = 1;
	}

	free(rc_path);
	free(tmp_path);
	return status;
}
