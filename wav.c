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
		/* carry on: don't give up on reading the file */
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

int
parse_fact(struct fact* fact, struct auinfo* info)
{
	if (fact == NULL || info == NULL)
		return -1;
	info->nframes = R32LE(fact->frames);
	return 0;
}

/* Read a WAV header: all chunks except the DATA chunk.
 * Note that the DATA chunk is not necessarily the last.
 * Return number of bytes read, or -1 on error. */
ssize_t
wav_readhdr(struct aufile* file)
{
	ssize_t got = 0;
	struct wavhdr head;
	struct chunk *ck;

	if ((got = read_riff(file->fd, &head.riff)) == -1) {
		warnx("error reading riff");
		return -1;
	}
	head.ncks = 0;
	file->hlen += got;
	while (head.ncks < MAXCHUNKS && (got = read_chunk(file->fd, &ck)) > 0) {
		if (ck->type == CHUNK_DATA) {
			/* Don't count it towards the header size,
			 * but remember where audio data starts. */
			file->dpos = file->hlen + 8;
		} else {
			file->hlen += got;
			head.chunk[head.ncks++] = ck;
		}
		if (ck->type == CHUNK_FMT) {
			parse_fmt(ck->data, &file->info);
		} else if (ck->type == CHUNK_FACT) {
			parse_fact(ck->data, &file->info);
		}
	}
	if (head.ncks == MAXCHUNKS)
		warnx("only reading the first %d chunks", NUMCHUNKS);
	if (got == -1) {
		warnx("error reading chunk");
		return -1;
	}
	if ((file->head = calloc(1, sizeof(head))) == NULL)
		err(1, NULL);
	memcpy(file->head, &head, sizeof(head));
	return file->hlen;
}

/* Write a WAV header at the start of an open file as per auinfo.
 * Seek there and back, so that subsequent samples are written correctly.
 * Return bytes written, or -1 on error. */
ssize_t
wav_writehdr(struct aufile* file)
{
	/*
	off_t pos;
	struct wavhdr hdr;
	if (NULL == info)
		return -1;
	if (-1 == (pos = lseek(fd, 0, SEEK_CUR)))
		return -1;
	if (-1 == lseek(fd, 0, SEEK_SET))
		return -1;
	*/
	/*
	memcpy(hdr.riff, "RIFF", 4);
	W32LE(hdr.size, 0);	
	memcpy(hdr.wave, "WAVE", 4);
	*/
	/*
	memcpy(hdr.fmt_, "fmt ", 4);
	W32LE(hdr.flen, 16);
	W16LE(hdr.afmt, WAVE_FORMAT_PCM);
	W16LE(hdr.chan, info->channels);
	W32LE(hdr.rate, info->srate);
	W32LE(hdr.bsec, 0);		
	W16LE(hdr.bypf, 0);	
	W16LE(hdr.bips, info->encoding & AU_BITSIZE_MASK);
	*/
	/* FIXME extension if needed
	unsigned char	elen[2];
	unsigned char	vbps[2];
	unsigned char	spkr[4];
	unsigned char	guid[16];
	*/
	/*
	memcpy(hdr.data, "data", 4);
	W32LE(hdr.dlen, 0);	
	if ((write(fd, &hdr, 36)) != 36)
		err(1, NULL);
	if (-1 == lseek(fd, pos, SEEK_SET))
		return -1;
	*/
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
