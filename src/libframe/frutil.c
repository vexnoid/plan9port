#include <u.h>
#include <libc.h>
#include <draw.h>
#include <mouse.h>
#include <frame.h>

int
_frcanfit(Frame *f, Point pt, Frbox *b)
{
	int left, w, nr;
	uchar *p;
	Rune r;
	Font *bfont;

	left = f->r.max.x-pt.x;
	if(b->nrune < 0)
		return b->minwid <= left;
	if(left >= b->wid)
		return b->nrune;
	bfont = BOXFONT(f, b);
	for(nr=0,p=b->ptr; *p; p+=w,nr++){
		r = *p;
		if(r < Runeself)
			w = 1;
		else
			w = chartorune(&r, (char*)p);
		left -= stringnwidth(bfont, (char*)p, 1);
		if(left < 0)
			return nr;
	}
	drawerror(f->display, "_frcanfit can't");
	return 0;
}

int
_frnewwid(Frame *f, Point pt, Frbox *b)
{
	int c, x;

	c = f->r.max.x;
	x = pt.x;
	if(b->nrune>=0 || b->bc!='\t')
		return b->wid;
	if(x+b->minwid > c)
		x = pt.x = f->r.min.x;
	x += f->maxtab;
	x -= (x-f->r.min.x)%f->maxtab;
	if(x-pt.x<b->minwid || x>c)
		x = pt.x+b->minwid;
	b->wid = x-pt.x;
	return b->wid;
}

int
frrunestep(Frame *f, int *x, Rune r, Frmarkup *fg)
{
	Frbox b;
	int wrapped;

	b.fg = fg;
	if(r=='\t' || r=='\n'){
		b.bc = r;
		b.nrune = -1;
		b.wid = 5000;
		b.minwid = r=='\n'? 0 : stringwidth(BOXFONT(f, &b), " ");
	}else{
		b.nrune = 1;
		b.wid = runestringnwidth(BOXFONT(f, &b), &r, 1);
	}
	wrapped = (b.nrune<0? b.minwid : b.wid) > f->r.max.x-*x;
	if(wrapped)
		*x = f->r.min.x;
	if(r == '\t')
		_frnewwid(f, Pt(*x, 0), &b);
	if(r == '\n')
		*x = f->r.min.x;
	else
		*x += b.wid;
	return wrapped;	/* r moved to the next row */
}

void
_frclean(Frame *f)	/* merge boxes that fit together on a line */
{
	Frbox *b;
	int nb;

	for(nb=0; nb<f->nbox-1; nb++){
		b = &f->box[nb];
		while(b[0].nrune>=0 && nb<f->nbox-1 && b[1].nrune>=0 && b[0].fg==b[1].fg
		     && b[0].bg==b[1].bg && b[0].pt.x+b[0].wid+b[1].wid<f->r.max.x){
			_frmergebox(f, nb);
			b = &f->box[nb];
		}
	}
}
