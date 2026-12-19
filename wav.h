#ifndef __AU_WAV_H_
#define __AU_WAV_H_

/*
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <fcntl.h>
*/

#include "audio.h"

struct ckhdr {
	char		ckid[4];
	unsigned char	size[4];
};

struct chunk {
#define CHUNK_UNKNOWN	(0x01)
#define CHUNK_DATA	(0x02)	/* the audio data itself */
#define CHUNK_BEXT	(0x03)	/* the broadcast extension, EBU XXXX */
#define CHUNK_FMT	(0x04)	/* format of the audio data */
#define CHUNK_FACT	(0x05)
#define CHUNK_CUE	(0x06)	/* markers in the audio data */
#define CHUNK_LIST	(0x07)	/* names of the markers */
#define CHUNK_MINF	(0x08)	/* Protools proprietary chunk */
#define CHUNK_ELM1	(0x09)	/* Protools proprietary chunk */
#define CHUNK_REGN	(0x0a)	/* Protools proprietary chunk */
#define CHUNK_UMID	(0x0b)	/* not the UMID part of the bext chunk */
	uint32_t	type;
	uint32_t	size;
	struct ckhdr	head;
	void*		data;
};

struct riff {
	char		riff[4]; /* "RIFF" */
	unsigned char	size[4]; /* size of file, minus these 8 bytes */
	char		wave[4]; /* "WAVE" */
};

struct fext {
	unsigned char	elen[2];	/* extension length */
	unsigned char	vbps[2];	/* valid bits per sample */
	unsigned char	spkr[4];	/* speaker position */
	unsigned char	guid[2];	/* subformat */
	unsigned char	fill[14];	/* =FEXTFILL */
#define FEXTFILL "\x00\x00\x00\x00\x10\x00\x80\x00\x00\xAA\x00\x38\x9B\x71"
};

struct fmt {
#define WAVE_FORMAT_UNKNOWN		(0x0000U)
#define WAVE_FORMAT_PCM			(0x0001U)
#define WAVE_FORMAT_ADPCM		(0x0002U)
#define WAVE_FORMAT_FLOAT		(0x0003U)
#define WAVE_FORMAT_ALAW		(0x0006U)
#define WAVE_FORMAT_ULAW		(0x0007U)
#define WAVE_FORMAT_OKI_ADPCM		(0x0010U)
#define WAVE_FORMAT_IMA_ADPCM		(0x0011U)
#define WAVE_FORMAT_DIGISTD		(0x0015U)
#define WAVE_FORMAT_DIGIFIX		(0x0016U)
#define WAVE_FORMAT_DOLBY_AC2		(0x0030U)
#define WAVE_FORMAT_GSM610		(0x0031U)
#define WAVE_FORMAT_ROCKWELL_ADPCM	(0x003bU)
#define WAVE_FORMAT_ROCKWELL_DIGITALK	(0x003cU)
#define WAVE_FORMAT_G721_ADPCM		(0x0040U)
#define WAVE_FORMAT_G728_CELP		(0x0041U)
#define WAVE_FORMAT_MPEG		(0x0050U)
#define WAVE_FORMAT_MPEGLAYER3		(0x0055U)
#define WAVE_FORMAT_G726_ADPCM		(0x0064U)
#define WAVE_FORMAT_G722_ADPCM		(0x0065U)
#define WAVE_FORMAT_EXTENSIBLE		(0xfffeU)
	unsigned char afmt[2];	/* one of the above */
	unsigned char chan[2];	/* number of channels */
	unsigned char rate[4];	/* frames per second */
	unsigned char bsec[4];	/* bytes per second */
	unsigned char bypf[2];	/* bytes per frame */
	unsigned char bips[2];	/* bits per sample */
	unsigned char extension[];
};

struct wavhdr {
#define MAXCHUNKS	32
	struct riff	riff;
	struct chunk*	chunks[MAXCHUNKS];
};

/*
void tell_chunk_header(chunk_header_t *ch);
int read_chunk_header(int fd, chunk_t *ck);
int read_chunk_data(int fd, chunk_t* ck);
int read_chunk(int fd, chunk_t **ck);

void tell_unknown(chunk_t* ck);
void tell_data(chunk_t* ck);
void tell_extension(fmt_extension_t* fext);
void tell_fmt(struct chunk* ck);
*/

ssize_t read_riff	(int, struct riff*);

ssize_t	wav_read_hdr	(int, struct auinfo *);
ssize_t	wav_write_hdr	(int, struct auinfo *);
int	wav_init	(struct aufile *);


struct bext {
	char	description[256];	/* 64 short + 192 long */
	char	originator[32];
	char	orig_ref[32];		/* see EBU Recommendation R99-1999 */
	char	orig_date[10];		/* yyyy-mm-dd */
	char	orig_time[8];		/* hh-mm-ss */
	/*
	// why does this screw up the alignment ...
	int32_t	timeref_lo;
	int32_t	timeref_hi;
	// ... while this works?
	// Both is 64bits, no?
	*/
	char	timeref[8];
	int16_t	version;
	char	umid[64];		/* SPMTE 330M */
	char	reserved[190];
	char	history[];		/* EBU R98-1999 */
};

void tell_bext(struct chunk*);

typedef struct {
	u_int32_t	samples;
} fact_t;

void tell_fact(struct chunk* ck);

typedef struct {
	u_int32_t	id;
	u_int32_t	position;
	char		data[4];
	u_int32_t	chunk_start;
	u_int32_t	block_start;
	u_int32_t	soffset;
} cuepoint_t;

typedef struct {
	u_int32_t npoints;
	cuepoint_t points[];
} cue_t;

void tell_cuepoint(cuepoint_t* cp);
void tell_cue(struct chunk* ck);

/*
typedef struct {
	char labl[4];
	u_int32_t size;
} labl_hdr_t;

typedef struct {
	u_int32_t cpid;
	char text[];
} labl_data_t;

typedef struct {
	labl_hdr_t header;
	labl_data_t data;
} labl_t;

void tell_labl(labl_t* labl);

typedef struct {
	char adtl[4];
	labl_t labels[];
} list_t;
*/

#endif
