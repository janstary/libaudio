#ifndef __AU_WAV_H_
#define __AU_WAV_H_

#include "audio.h"

struct wavhdr {
	char		riff[4]; /* "RIFF" */
	unsigned char	size[4]; /* file size minus these 8 bytes */
	char		wave[4]; /* "WAVE" */
	char		fmt_[4];  /* "fmt " */
	unsigned char	flen[4]; /* fmt size minus these 8 bytes: 16, 18, 40 */
#define WAVE_FORMAT_INT		0x0001
#define WAVE_FORMAT_FLOAT	0x0003
#define WAVE_FORMAT_ALAW 	0x0006
#define WAVE_FORMAT_ULAW 	0x0007
#define WAVE_FORMAT_EXTENSIBLE 	0xfffe	/* determined by guid */
	unsigned char	afmt[2];	/* one of the above */
	unsigned char	chan[2];	/* number of channels */
	unsigned char	rate[4];	/* frames per second */
	unsigned char	bsec[4];	/* bytes per second */
	unsigned char	bypf[2];	/* bytes per frame */
	unsigned char	bips[2];	/* bits per sample */
	unsigned char	elen[2];	/* extension length */
	unsigned char	vbps[2];	/* valid bits per sample */
	unsigned char	spkr[4];	/* speaker position */
	unsigned char	guid[16];	/* subformat */
	char		data[4];	/* "data" */
	unsigned char	dlen[4];	/* bytes */
};

ssize_t	wav_read_hdr(int, struct auinfo *);
ssize_t	wav_write_hdr(int, struct auinfo *);
int	wav_init(struct aufile *);

#endif
