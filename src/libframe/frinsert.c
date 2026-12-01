#include <u.h>
#include <libc.h>
#include <draw.h>
#include <mouse.h>
#include <frame.h>

#define	DELTA	25
#define	TMPSIZE	256
static Frame		frame;

static
void
bxscan(Frame *f, Rune *sp, Rune *ep, Frmarkup *fg, Image *bg)
{
	int w, c, nb, delta, nl, nr, rw;
	Frbox *b;
	char *s, tmp[TMPSIZE+3];	/* +3 for rune overflow */
	uchar *p;
	Font *bfont;

	bfont = FGFONT(f, fg);
	frame.r = f->r;
	frame.b = f->b;
	frame.font = f->font;
	frame.maxtab = f->maxtab;
	frame.nbox = 0;
	frame.nchars = 0;
	memmove(frame.cols, f->cols, sizeof frame.cols);
	delta = DELTA;
	nl = 0;
	for(nb=0; sp<ep && nl<=f->maxlines; nb++,frame.nbox++){
		if(nb == frame.nalloc){
			_frgrowbox(&frame, delta);
			if(delta < 10000)
				delta *= 2;
		}
		b = &frame.box[nb];
		c = *sp;
		if(c=='\t' || c=='\n'){
			b->bc = c;
			b->wid = 5000;
			b->minwid = (c=='\n')? 0 : stringwidth(bfont, " ");
			b->nrune = -1;
			if(c=='\n')
				nl++;
			frame.nchars++;
			sp++;
		}else{
			s = tmp;
			nr = 0;
			w = 0;
			while(sp < ep){
				c = *sp;
				if(c=='\t' || c=='\n')
					break;
				rw = runetochar(s, sp);
				if(s+rw >= tmp+TMPSIZE)
					break;
				w += runestringnwidth(bfont, sp, 1);
				sp++;
				s += rw;
				nr++;
			}
			*s++ = 0;
			p = _frallocstr(f, s-tmp);
			b = &frame.box[nb];
			b->ptr = p;
			memmove(p, tmp, s-tmp);
			b->wid = w;
			b->nrune = nr;
			frame.nchars += nr;
		}
		b->fg = fg;
		b->bg = bg;
		b->pt.y = -1;	/* not on the screen yet */
		b->lineht = 0;
	}
}

void
frinsert(Frame *f, Rune *sp, Rune *ep, ulong p0, Frmarkup *fg, Image *bg)
{
	int n, n0;
	ulong nc;

	if(p0>f->nchars || sp==ep || f->b==nil)
		return;
	if(f->p0 == f->p1)
		frtick(f, frptofchar(f, f->p0), 0);
	n0 = _frfindbox(f, 0, 0, p0);
	bxscan(f, sp, ep, fg, bg);
	nc = f->nchars;
	if(frame.nchars < ep-sp){
		/* the new text fills the frame, so the old text after it can't stay */
		if(n0 < f->nbox)
			_frdelbox(f, n0, f->nbox-1);
		f->nchars = p0;
	}
	_fraddbox(f, n0, frame.nbox);
	for(n=0; n<frame.nbox; n++)
		f->box[n0+n] = frame.box[n];
	f->nchars += frame.nchars;
	if(f->p0 >= p0)
		f->p0 += frame.nchars;
	if(f->p1 >= p0)
		f->p1 += frame.nchars;
	f->modified = 1;
	_frreflow(f, p0);
	if(f->nchars-nc < ep-sp)	/* some didn't fit; textfill needs to know */
		f->lastlinefull = 1;
	if(f->p0 == f->p1)
		frtick(f, frptofchar(f, f->p0), 1);
}
