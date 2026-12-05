#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <stdio.h>
#include <errno.h>
#include <err.h>

#include "audio.h"
#include "wav.h"

struct {
	char	suff[8];
	char	name[64];
} filetypes[] = {
/* AU_FILETYPE_UNKNOWN	*/ { "",	""		},
/* AU_FILETYPE_RAW	*/ { "raw",	"raw audio"	},
/* AU_FILETYPE_WAV	*/ { "wav",	"wav audio"	},
};

uint8_t
suff2type(const char* suff)
{
	int i;
	if (suff == NULL)
		return AU_FILETYPE_UNKNOWN;
	for (i = 1; i < NUMTYPES; i++)
		if (0 == strncasecmp(suff, filetypes[i].suff, 4))
			return i;
	return AU_FILETYPE_UNKNOWN;
}

uint8_t
name2type(const char* path)
{
	char *suff = NULL;
	if (path == NULL)
		return AU_FILETYPE_UNKNOWN;
	if (0 == strcmp(path, "-"))
		return AU_FILETYPE_RAW;
	if ((suff = strrchr(path, '.')) == NULL)
		return AU_FILETYPE_UNKNOWN;
	return suff2type(++suff);
}

struct aufile*
auopen(const char* path, int mode, struct auinfo* info)
{
	mode_t rw = 0 ;
	struct aufile* file = NULL;
	if (path == NULL)
		return NULL;
	if (strlen(path) == 0)
		return NULL;
	if (info == NULL)
		info = calloc(1, sizeof(struct auinfo));
	if (info->filetype == AU_FILETYPE_UNKNOWN)
		info->filetype = name2type(path);
	if (info->filetype == AU_FILETYPE_UNKNOWN) {
		warnx("Filetype of '%s' unknown.", path);
		return NULL;
	}
	if (info->filetype == AU_FILETYPE_RAW || mode == AU_WRITE) {
		if (info->srate == 0) {
			warnx("sample rate of '%s' unknown", path);
			return NULL;
		}
		if ((info->encoding & AU_ENCTYPE_MASK) == 0) {
			warnx("encoding type of '%s' unknown", path);
			return NULL;
		}
		if ((info->encoding & AU_ENCODING_MASK) == 0) {
			warnx("encoding of '%s' unknown", path);
			return NULL;
		}
		if ((info->encoding & AU_BITSIZE_MASK) == 0) {
			warnx("sample size of '%s' unknown", path);
			return NULL;
		}
		if ((info->encoding & AU_ORDER_MASK) == 0
		&&  (info->encoding & AU_BITSIZE_MASK) > 8) {
			/* FIXME just use the native byteorder */
			warnx("byte order of '%s' unknown", path);
			return NULL;
		}
		if (info->channels == 0) {
			warnx("number of channels in '%s' unknown", path);
			return NULL;
		}
	}
	if ((file = calloc(1, sizeof(struct aufile))) == NULL)
		err(1, NULL);
	if (strcmp(path, "-") == 0) {
		if (mode == AU_READ) {
			fprintf(stderr, "Reading stdin\n");
			file->fd = STDIN_FILENO;
		} else if (mode == AU_WRITE) {
			fprintf(stderr, "Writing stdout\n");
			file->fd = STDOUT_FILENO;
		}
	} else {
		rw = mode == AU_READ
			? O_RDONLY : O_WRONLY|O_CREAT|O_TRUNC;
		if ((file->fd = open(path, rw, 0644)) == -1) {
			warnx("%s", path);
			goto err;
		}
	}
	file->info = info;
	file->mode = mode;
	file->path = strdup(path);
	switch (file->info->filetype) {
		case AU_FILETYPE_RAW:
			break;
		case AU_FILETYPE_WAV:
			wav_init(file);
			break;
		default:
			warnx("Unknown filetype of %s", path);
			goto err;
			break;
	}
	if (file->mode == AU_READ) {
		file->au_read_hdr(file->fd, file->info);
	}
	if (file->mode == AU_WRITE) {
		file->au_write_hdr(file->fd, file->info);
	}
	return file;
err:
	free(file);
	return NULL;
}

int
auclose(struct aufile * file)
{
	if (file) {
		if (file->fd) {
			/* FIXME fix length(s) in the header
			 * if we are writing and the file is seekable. */
		}
		return close(file->fd);
	}
	return -1;
}
