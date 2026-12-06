#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <err.h>

#include "audio.h"
#include "wav.h"

/* Read a WAV header from an open file and fill auinfo accordingly.
 * Return 0 on success, or -1 on error. */
ssize_t
wav_read_hdr(int fd, struct auinfo* info)
{
	uint16_t flen = 0;
	uint16_t elen = 0;
	struct wavhdr hdr;
	if (NULL == info) {
		warnx("nowhere to store wav info");
		return -1;
	}
	if (info->filetype != AU_FILETYPE_WAV) {
		warnx("not a wav file");
		return -1;
	}
	if (read(fd, &hdr, 36) != 36) {
		warnx("error reading wav header");
		return -1;
	}
	if (strncmp(hdr.riff, "RIFF", 4)) {
		warnx("WAVE chunk not found");
		return -1;
	}
	if (strncmp(hdr.wave, "WAVE", 4)) {
		warnx("WAVE chunk not found");
		return -1;
	}
	if (strncmp(hdr.fmt_, "fmt ", 4)) {
		warnx("fmt chunk not found");
		return -1;
	}
	info->channels = R16LE(hdr.chan);
	info->srate = R32LE(hdr.rate);
	switch (R16LE(hdr.afmt)) {
		case WAVE_FORMAT_INT:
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
			/* FIXME should have a format extension */
			break;
		default:
			/* FIXME ilegal */
			break;
	}
	switch (flen = R32LE(hdr.flen)) {
		case 16:
			/* contained in the above */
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
	return 0;
}

/* Write a WAV header at the start of an open file as per auinfo.
 * Seek there and back, so that subsequent samples are written correctly.
 * Return 0 for success, -1 on error. */
ssize_t
wav_write_hdr(int fd, struct auinfo* info)
{
	off_t pos;
	struct wavhdr hdr;
	if (NULL == info)
		return -1;
	if (-1 == (pos = lseek(fd, 0, SEEK_CUR)))
		return -1;
	if (-1 == lseek(fd, 0, SEEK_SET))
		return -1;
	memcpy(hdr.riff, "RIFF", 4);
	W32LE(hdr.size, 0);		/* FIXME */
	memcpy(hdr.wave, "WAVE", 4);
	memcpy(hdr.fmt_, "fmt ", 4);
	W32LE(hdr.flen, 16);
	W16LE(hdr.afmt, WAVE_FORMAT_INT);	/* FIXME */
	W16LE(hdr.chan, info->channels);
	W32LE(hdr.rate, info->srate);
	W32LE(hdr.bsec, 0);		/* FIXME */
	W16LE(hdr.bypf, 0);		/* FIXME */
	W16LE(hdr.bips, info->encoding & AU_BITSIZE_MASK);
	/* FIXME extension if needed
	unsigned char	elen[2];
	unsigned char	vbps[2];
	unsigned char	spkr[4];
	unsigned char	guid[16];
	*/
	memcpy(hdr.data, "data", 4);
	W32LE(hdr.dlen, 0);		/* FIXME */
	if ((write(fd, &hdr, 36)) != 36)
		err(1, NULL);
	if (-1 == lseek(fd, pos, SEEK_SET))
		return -1;
	return 0;
}

int
wav_init(struct aufile *file)
{
	if (file == NULL || file->info == NULL)
		return -1;
	if (file->info->filetype != AU_FILETYPE_WAV) {
		warnx("Will not intitialize non WAV file as WAV");
		return -1;
	}
	file->au_read_hdr = wav_read_hdr;
	file->au_write_hdr = wav_write_hdr;
	return 0;
}
