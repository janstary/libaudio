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

/* Open an audiofile, possibly overriding the file type and audio header
 * with the provided type and the provided auinfo. Return a pointer to the
 * aufile structure (allocated here), or NULL on error. */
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
	if (info->type == AU_FILETYPE_UNKNOWN)
		info->type = name2type(path);
	if (info->type == AU_FILETYPE_UNKNOWN) {
		warnx("%s: unknown file type", path);
		return NULL;
	}
	if (info->type == AU_FILETYPE_RAW || mode == AU_WRITE) {
		if (info->rate == 0) {
			warnx("%s: sample rate not specified", path);
			return NULL;
		}
		if ((info->encoding & AU_ENCTYPE_MASK) == 0) {
			warnx("%s: encoding type not specified", path);
			return NULL;
		}
		if ((info->encoding & AU_ENCODING_MASK) == 0) {
			warnx("%s: encoding not specified", path);
			return NULL;
		}
		if ((info->encoding & AU_BITSIZE_MASK) == 0) {
			warnx("%s: sample size not specified", path);
			return NULL;
		}
		if ((info->encoding & AU_ORDER_MASK) == 0
		&&  (info->encoding & AU_BITSIZE_MASK) > 8) {
			/* FIXME some filetypes/encodings imply the order */
			warnx("%s: byte order not specified", path);
			return NULL;
		}
		if (info->chan == 0) {
			warnx("%s: number of channels not specified", path);
			return NULL;
		}
	}
	if ((file = calloc(1, sizeof(struct aufile))) == NULL)
		err(1, NULL);
	if (strcmp(path, "-") == 0) {
		if (mode == AU_READ) {
			file->fd = STDIN_FILENO;
		} else if (mode == AU_WRITE) {
			file->fd = STDOUT_FILENO;
		}
	} else {
		rw = mode == AU_READ ? O_RDONLY : O_WRONLY|O_CREAT|O_TRUNC;
		if ((file->fd = open(path, rw, 0644)) == -1) {
			warnx("%s", path);
			goto err;
		}
	}
	file->info = info; /* FIXME make a copy */
	file->mode = mode;
	file->path = strdup(path);
	if ((file->head = calloc(1, sizeof(struct header))) == NULL)
		err(1, NULL);
	switch (info->type) {
		case AU_FILETYPE_RAW:
			break;
		case AU_FILETYPE_WAV:
			wav_init(file);
			break;
		default:
			warnx("%s: file type unknown", path);
			goto err;
			break;
	}
	if (file->mode == AU_READ) {
		file->readhdr(file->fd, file->head);
		/* FIXME figure out the auinfo from the header */
	}
	if (file->mode == AU_WRITE) {
		/* FIXME figure the header out from the auinfo */
		file->writehdr(file->fd, file->head);
	}
	return file;
err:
	free(file); /* FIXME free the subsctructures */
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
