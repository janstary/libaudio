#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <err.h>

#include "audio.h"
#include "wav.h"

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
		return -1; /* FIXME carry on? */
	}
	if (strncmp(riff->wave, "WAVE", 4)) {
		warnx("WAVE header not found");
		return -1;
	}
	return 12;
}

/*
void
prckhdr(ckhdr *ch)
{
	char buf[64];
	snprintf(buf, 7+4+1, "CHUNK: %s", ch->ckid);
	snprintf(buf+7+4, 32, " (%d bytes)\n", ch->size);
	printf(buf);
}
*/

/* FIXME redo the spaghetti ifelse into an array search */
void
init_chunk(struct chunk *ck)
{
	if (ck == NULL)
		return;
	ck->type = CHUNK_UNKNOWN;
	if (strncmp(ck->head.ckid, "fmt ", 4) == 0)
		ck->type = CHUNK_FMT;
	if (strncmp(ck->head.ckid, "data", 4) == 0)
		ck->type = CHUNK_DATA;
	/*
	if (strncmp(ck->header->ckid, "bext", 4) == 0) {
		ck->type = CHUNK_BEXT;
		ck->tell = tell_bext;
	}
	if (strncmp(ck->header->ckid, "fact", 4) == 0) {
		ck->type = CHUNK_FACT;
		ck->tell = tell_fact;
	}
	if (strncmp(ck->header->ckid, "cue ", 4) == 0) {
		ck->type = CHUNK_CUE;
		ck->tell = tell_cue;
	}
	if (strncmp(ck->header->ckid, "list", 4) == 0) {
		ck->type = CHUNK_LIST;
		ck->tell = tell_list;
	}
	if (strncmp(ck->header->ckid, "minf", 4) == 0) {
		ck->type = CHUNK_MINF;
		ck->tell = tell_minf;
	}
	if (strncmp(ck->header->ckid, "elm1", 4) == 0) {
		ck->type = CHUNK_ELM1;
		ck->tell = tell_elm1;
	}
	if (strncmp(ck->header->ckid, "regn", 4) == 0) {
		ck->type = CHUNK_REGN;
		ck->tell = tell_regn;
	}
	if (strncmp(ck->header->ckid, "umid", 4) == 0) {
		ck->type = CHUNK_UMID;
	}
	*/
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
	printf("next chunk %u is %u bytes\n", ck->type, ck->size);
	if ((ck->data = calloc(1, ck->size)) == NULL)
		err(1, NULL);
	if (ck->type == CHUNK_DATA) {
		/* This is the actual audio data; skip reading this now
		* (the caller will want to remember the position though).
		* Note that it is legal for other chunks to follow,
		* so the header * does not necessarily end here. */
		if (lseek(fd, get, SEEK_CUR) == -1)
			err(1, NULL);
		return 8 + ck->size;
	}
	if ((got = read(fd, ck->data, get)) == -1)
		err(1, NULL);
	if (got != get)
		warnx("only got %u != %u bytes of chunk data", got, get);
	tot += got;
	return tot;
}

/* Read a WAV header from an open file.
 * Return number of bytes read, or -1 on error. */
ssize_t
wav_readhdr(int fd, struct header* hdr)
{
	int i = 0;
	ssize_t got = 0;
	ssize_t tot = 0;
	struct riff riff;
	struct ckhdr ckhdr;
	struct chunk *chunk[MAXCHUNKS];
	struct chunk *ck;

	if ((got = read_riff(fd, &riff)) == -1) {
		warnx("error reading riff");
		return -1;
	}
	tot += got;

	/* RIFF WAVE header does not tell the total heder size,
	 * so we need to read the chunks one by one and sum it up. */

	while (i < MAXCHUNKS && (got = read_chunk(fd, &ck)) > 0)
		printf("got chunk\n");
		chunk[i++] = ck;

	/*
	if (c < 0) {
		fprintf(stderr, "Cannot read next chunk\n");
		return -1;
	}

	for (i = 0 ; i < n ; i++) {
		ck = chunks[i];
		tell_chunk_header(ck->header);
		(ck->tell)(ck);
	}
	*/

	return tot;
}

ssize_t
wav_parse(int fd, struct aufile* file)
{
	ssize_t r = 0;
	ssize_t tot = 0;
	/*
	uint16_t flen = 0;
	uint16_t elen = 0;
	struct wavhdr hdr;
	if (NULL == info) {
		warnx("nowhere to store wav info");
		return -1;
	}
	if (info->type != AU_FILETYPE_WAV) {
		warnx("not a wav file");
		return -1;
	}
	if ((r = read_riff(fd, &hdr.riff)) == -1) {
		warnx("error reading riff");
		return -1;
	}
	tot += r;
	printf("read %d, size %d\n", r, R32LE(hdr.riff.size));
	if (read(fd, &hdr, 36) != 36) {
		warnx("error reading wav header");
		return -1;
	}
	*/
	/*
	if (strncmp(hdr.fmt_, "fmt ", 4)) {
		warnx("fmt chunk not found");
		return -1;
	}
	info->channels = R16LE(hdr.chan);
	info->srate = R32LE(hdr.rate);
	switch (R16LE(hdr.afmt)) {
		case WAVE_FORMAT_PCM:
			info->encoding |= AU_ENCTYPE_PCM;
			info->encoding |= (R16LE(hdr.bips) > 8)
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
	switch (flen = R32LE(hdr.flen)) {
		case 16:
			break;
		case 18:
		case 40:
			if (read(fd, &hdr.elen, 2) != 2) {
				warnx("error reading fmt extension length");
				return -1;
			}
			elen = R16LE(hdr.elen);
			break;
		default:
			break;
	}
	switch (elen) {
		case 0:
			break;
		case 22:
			if (read(fd, &hdr.vbps, 22) != 22) {
				warnx("error reading wav fmt extension");
				return -1;
			}
			break;
		default:
			break;
	}
	info->encoding |= AU_ORDER_LE;
	info->encoding |= R16LE(hdr.bips);
	if (read(fd, &hdr.data, 8) != 8) {
		warnx("error reading data chunk");
		return -1;
	}
	if (strncmp(hdr.data, "data", 4)) {
		warnx("data chunk not found");
		return -1;
	}
	*/
	return 0;
}

/* Write a WAV header at the start of an open file as per auinfo.
 * Seek there and back, so that subsequent samples are written correctly.
 * Return bytes written, or -1 on error. */
ssize_t
wav_writehdr(int fd, struct header* h)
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
	if (file == NULL || file->info == NULL)
		return -1;
	if (file->info->type != AU_FILETYPE_WAV) {
		warnx("Will not intitialize non WAV file as WAV");
		return -1;
	}
	file->readhdr = wav_readhdr;
	file->writehdr = wav_writehdr;
	return 0;
}
