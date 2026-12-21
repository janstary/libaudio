#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <err.h>

#include "audio.h"
#include "wav.h"

struct cktype {
	char		ckid[8];
	uint32_t	type;
} cktypes[] = {
	{ "fmt ", CHUNK_FMT	},
	{ "data", CHUNK_DATA	},
	{ "bext", CHUNK_BEXT	},
	{ "fact", CHUNK_FACT	},
	{ "cue ", CHUNK_CUE	},
	{ "list", CHUNK_LIST	},
	{ "minf", CHUNK_MINF	},
	{ "elm1", CHUNK_ELM1	},
	{ "regn", CHUNK_REGN	},
	{ "umid", CHUNK_UMID	},
};
#define NUMCHUNKS ((unsigned) ((sizeof(cktypes) / sizeof(struct cktype))))

/* Read a RIFF header from an open file.
 * Return number of bytes read, or -1 on error. */
ssize_t
read_riff(int fd, struct riff *riff)
{
	uint32_t size;
	struct stat buf;
	if (fstat(fd, &buf) < 0)
		err(1, NULL);
	if (read(fd, riff, 12) != 12) {
		warnx("error reading RIFF header");
		return -1;
	}
	if (strncmp(riff->riff, "RIFF", 4)) {
		warnx("RIFF header not found");
		return -1;
	}
	size = R32LE(riff->size);
	if (size != buf.st_size - 8) {
		warnx("RIFF header broken: size %d != %lld", size, buf.st_size);
		/* no reason to give up on reading the file */
	}
	if (strncmp(riff->wave, "WAVE", 4)) {
		warnx("WAVE header not found");
		return -1;
	}
	return 12;
}

void
init_chunk(struct chunk *ck)
{
	unsigned i;
	if (ck == NULL)
		return;
	ck->type = CHUNK_UNKNOWN;
	for (i = 0; i < NUMCHUNKS; i++) {
		if (strncmp(ck->head.ckid, cktypes[i].ckid, 4) == 0)
			ck->type = cktypes[i].type;
	}
}

/* Read the next chunk from an open file.
 * Return bytes read, 0 for EOF, -1 for error. */
int
read_chunk(int fd, struct chunk **chunk)
{
	int got = 0;
	int get = 0;
	int tot = 0;
	struct chunk *ck;
	struct ckhdr hdr;

	if ((got = read(fd, &hdr, 8)) == -1) {
		err(1, NULL);
	} else if (got == 0) {
		return 0;
	} else if (got != 8) {
		warnx("error reading chunk header");
		return got;
	}
	tot += got;
	get = R32LE(hdr.size);
	if ((ck = *chunk = calloc(1, sizeof(struct chunk))) == NULL)
		err(1, NULL);
	ck->head = hdr;
	ck->size = get;
	init_chunk(ck);
	/*printf("chunk %u (%u bytes)\n", ck->type, ck->size);*/
	if (ck->type == CHUNK_DATA) {
	/* The actual audio data; skip this when reading the header
	 * (the caller will surely want to remember the position though).
	 * It is legal for other chunks to follow, so the "header" does
	 * not necessarily end here. */
		if (lseek(fd, get, SEEK_CUR) == -1)
			err(1, NULL);
		return tot + ck->size;
	}
	if ((ck->data = calloc(1, ck->size)) == NULL)
		err(1, NULL);
	if ((got = read(fd, ck->data, get)) == -1)
		err(1, NULL);
	if (got != get)
		warnx("only got %u != %u bytes of chunk data", got, get);
	tot += got;
	return tot;
}

/* Set up the file's auinfo according to the FMT chunk;
 * only set those members that are not already set. */
int
parse_fmt(struct fmt* fmt, struct auinfo* info)
{
	if (fmt == NULL || info == NULL)
		return -1;
	info->chan = R16LE(fmt->chan);
	info->rate = R32LE(fmt->rate);
	switch (R16LE(fmt->afmt)) {
		case WAVE_FORMAT_PCM:
			info->encoding |= AU_ENCTYPE_PCM;
			info->encoding |= (R16LE(fmt->bips) > 8)
				? AU_ENCODING_SIGNED : AU_ENCODING_UNSIGNED;
			break;
		case WAVE_FORMAT_FLOAT:
			info->encoding |= AU_ENCTYPE_PCM;
			info->encoding |= AU_ENCODING_FLOAT;
			break;
		case WAVE_FORMAT_ALAW:
			info->encoding |= AU_ENCTYPE_LOG;
			info->encoding |= AU_ENCODING_ALAW;
			break;
		case WAVE_FORMAT_ULAW:
			info->encoding |= AU_ENCTYPE_LOG;
			info->encoding |= AU_ENCODING_ULAW;
			break;
		case WAVE_FORMAT_EXTENSIBLE:
			// FIXME should have a format extension
			break;
		default:
			// FIXME
			break;
	}
	info->encoding |= R16LE(fmt->bips);
	info->encoding |= AU_ORDER_LE;
	return 0;
}

/* Read a WAV header: all chunks except the DATA chunk. Note that the DATA
 * chunk is not necessarily the last. Keep the chunks we don't use for auinfo:
 * don't discard metadata. Return number of bytes read, or -1 on error.
 * FIXME: that's file->hlen, so what should we return instead? */
ssize_t
wav_readhdr(struct aufile* file)
{
	ssize_t got = 0;
	struct chunk *ck;
	struct wavhdr *head;

	if ((head = file->head = calloc(1, sizeof(struct wavhdr))) == NULL)
		err(1, NULL);
	if ((got = read_riff(file->fd, &head->riff)) == -1) {
		warnx("error reading riff");
		return -1;
	}
	file->hlen += got;
	while (head->ncks < MAXCHUNKS && (got= read_chunk(file->fd, &ck)) > 0) {
		if (ck->type == CHUNK_DATA) {
			/* Don't count it towards the header size,
			 * but remember where audio data starts. */
			file->dpos = file->hlen + sizeof(struct ckhdr);
			if (file->mode == AU_READ)
				file->rpos = file->dpos;
		} else {
			head->chunk[head->ncks++] = ck;
			file->hlen += got;
		}
		if (ck->type == CHUNK_FMT) {
			parse_fmt(ck->data, &file->info);
		}
	}
	if (head->ncks == MAXCHUNKS)
		warnx("only reading the first %d chunks", NUMCHUNKS);
	if (got == -1) {
		warnx("error reading chunk");
		return -1;
	}
	if (file->mode == AU_WRITE)
		file->wpos = file->hlen;
	return file->hlen;
}

/* Write a WAV header at the start of an open file. If we are already writing
 * samples, seek to the header and back, so that further samples are written
 * where they belong. Return bytes written, or -1 on error. */
ssize_t
wav_writehdr(struct aufile* file)
{
	off_t size;
	off_t pos = 0;
	struct fmt fmt;
	struct riff riff;
	struct chunk chunk;
	struct wavhdr * hdr;
	if (file == NULL || file->head == NULL ) {
		warnx("cannot write a null header");
		return -1;
	}
	if (file->mode != AU_WRITE) {
		warnx("file is not open for writing");
		return -1;
	}
	hdr = (struct wavhdr*) file->head;
	if (file->wpos) {
		if ((pos = lseek(file->fd, 0, SEEK_CUR))) {
			warn("cannot get file position");
			return -1;
		}
		if (-1 == lseek(file->fd, 0, SEEK_SET)) {
			warn("cannot seek to start of file");
			return -1;
		}
	}
	size = 1234; /* FIXME stat() */
	memcpy(riff.riff, "RIFF", 4);
	memcpy(riff.wave, "WAVE", 4);
	W32LE(riff.size, size - 8);
	if (write(file->fd, &riff, 12) != 12)
		err(1, NULL);
	memcpy(chunk.head.ckid, "fmt ", 4);
	W32LE(chunk.head.size, 16);
	if (write(file->fd, &chunk.head, 8) != 8)
		err(1, NULL);
	W16LE(fmt.afmt, WAVE_FORMAT_PCM);
	W16LE(fmt.chan, file->info.chan);
	W32LE(fmt.rate, file->info.rate);
	W32LE(fmt.bsec, 0); /* FIXME */
	W16LE(fmt.bypf, 0); /* FIXME */
	W16LE(fmt.bips, file->info.encoding & AU_BITSIZE_MASK);
	if (write(file->fd, &fmt, 12) != 12)
		err(1, NULL);
	/* FIXME extension if needed
	unsigned char	elen[2];
	unsigned char	vbps[2];
	unsigned char	spkr[4];
	unsigned char	guid[16];
	*/
	/* prepare and write PAD if needed */
	/* write the "data" chunk header */
	memcpy(chunk.head.ckid, "data", 4);
	W32LE(chunk.head.size, size - 8);  /* FIXME */
	if ((write(file->fd, &chunk.head, 8)) != 8)
		err(1, NULL);
	if ((pos) && lseek(file->fd, pos, SEEK_SET) == -1)
		err(1, NULL);
	return 0;
}

int
wav_init(struct aufile *file)
{
	if (file == NULL)
		return -1;
	if (file->info.type != AU_FILETYPE_WAV) {
		warnx("Will not intitialize non WAV file as WAV");
		return -1;
	}
	file->readhdr = wav_readhdr;
	file->writehdr = wav_writehdr;
	return 0;
}
