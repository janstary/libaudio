#ifndef __AU_AUDIO_H_
#define __AU_AUDIO_H_

#include <inttypes.h>
#include <sys/types.h>
#include <sys/stat.h>

/* Read and write multibyte integers in the given byte order.
 * The extra variable in the W*() makes it possible to use e.g.
 * W16LE(p, *s++) without incrementing _s_ more than once. */

#define R16LE(p) ((uint16_t)((p[0]<<0) | (p[1]<<8) ))
#define R16BE(p) ((uint16_t)((p[1]<<0) | (p[0]<<8) ))
#define R32LE(p) ((uint32_t)((p[0]<<0) | (p[1]<<8) | (p[2]<<16) | (p[3]<<24)))
#define R32BE(p) ((uint32_t)((p[3]<<0) | (p[2]<<8) | (p[1]<<16) | (p[0]<<24)))

#define W16LE(p,s) {		\
	uint16_t _s = s;	\
	p[0] = ((_s) >> 0);	\
	p[1] = ((_s) >> 8);	\
}

#define W16BE(p,s) {		\
	uint16_t _s = s;	\
	p[0] = ((_s) >> 8);	\
	p[1] = ((_s) >> 0);	\
}

#define W32LE(p,s) {		\
	uint32_t _s = s;	\
	p[0] = ((_s) >>  0);	\
	p[1] = ((_s) >>  8);	\
	p[2] = ((_s) >> 16);	\
	p[3] = ((_s) >> 24);	\
}

#define W32BE(p,s) {		\
	uint32_t _s = s;	\
	p[0] = ((_s) >> 24);	\
	p[1] = ((_s) >> 16);	\
	p[2] = ((_s) >>  8);	\
	p[3] = ((_s) >>  0);	\
}

/* typedef union { uint32_t u; float f;
} ufloat;

static inline float
RFLE(unsigned char* p)
{
	ufloat uf;
	uf.u = (uint32_t)R32LE(p);
	return uf.f;
}

static inline float
RFBE(unsigned char* p)
{
	ufloat uf;
	uf.u = (uint32_t)R32BE(p);
	return uf.f;
}

#define WFLE(p,s) { ufloat uf; uf.f = s; W32LE(p, uf.u); }
#define WFBE(p,s) { ufloat uf; uf.f = s; W32BE(p, uf.u); }
*/

struct auinfo {
#define AU_FILETYPE_UNKNOWN	0
#define	AU_FILETYPE_RAW		1
#define	AU_FILETYPE_WAV		2
#define NUMTYPES		3
	int			type;
	uint16_t		chan;
	uint32_t		rate;
#define AU_ENCTYPE_MASK		0xff000000
#define AU_ENCODING_MASK	0x00ff0000
#define AU_ORDER_MASK		0x0000ff00
#define AU_BITSIZE_MASK		0x000000ff
#define AU_ENCTYPE_UNKNOWN	0x00000000
#define AU_ENCTYPE_PCM		0x01000000
#define AU_ENCTYPE_LOG		0x02000000
#define AU_ENCODING_UNKNOWN	0x00000000
#define AU_ENCODING_SIGNED	0x00010000
#define AU_ENCODING_UNSIGNED	0x00020000
#define AU_ENCODING_FLOAT	0x00030000
#define AU_ENCODING_ALAW	0x00060000
#define AU_ENCODING_ULAW	0x00070000
#define AU_ORDER_NONE		0x00000000
#define AU_ORDER_LE		0x00000100
#define AU_ORDER_BE		0x00000200
	uint32_t		encoding;
	uint64_t		nframes;
};

struct aufile {
	int			fd;
	char *			path;
#define AU_READ			0
#define AU_WRITE		1
	int			mode;
	size_t			dpos; /* audio data starts at this byte	*/
	size_t			rpos; /* next sample will be red from here */
	size_t			wpos; /* next sample will be written here */
	size_t			hlen; /* header length: all metadata	*/
	void *			head;
	struct auinfo		info;

	ssize_t (*readhdr)	(struct aufile*);
	ssize_t (*writehdr)	(struct aufile*);
};

uint8_t		suff2type (const char*);
uint8_t		name2type (const char*);

struct aufile*	auopen	(const char*, int, struct auinfo*);
int		auclose	(struct aufile*);

ssize_t		auread	(struct aufile*, void*, size_t);
ssize_t		auwrite	(struct aufile*, void*, size_t);

#endif
