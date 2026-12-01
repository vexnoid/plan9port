#include <u.h>
#include <libc.h>
#include <draw.h>
#include <mouse.h>
#include <frame.h>

Point
frptofchar(Frame *f, ulong p)
{
	Frbox *b;
	Point pt;

	for(b=f->box; b<f->box+f->nbox; b++){
		if(p < NRUNE(b)){
			pt = b->pt;
			if(b->nrune > 0)
				pt.x += stringnwidth(BOXFONT(f, b), (char*)b->ptr, p);
			return pt;
		}
		p -= NRUNE(b);
	}
	/* after the last box */
	if(f->nbox == 0)
		return f->r.min;
	b--;
	pt = b->pt;
	if(b->nrune<0 && b->bc=='\n'){
		pt.x = f->r.min.x;
		pt.y += b->lineht;
	}else
		pt.x += b->wid;
	return pt;
}

ulong
frcharofpt(Frame *f, Point pt)
{
	int w, x;
	uchar *s;
	Frbox *b, *e;
	ulong p;
	Rune r;

	/* above the frame is before its text, but not just above its first line */
	if(pt.y <= f->r.min.y-f->font->height)
		return 0;
	if(pt.y < f->r.min.y)
		pt.y = f->r.min.y;
	if(pt.x > f->r.max.x)
		pt.x = f->r.max.x;
	p = 0;
	e = f->box+f->nbox;
	for(b=f->box; b<e && b->pt.y+b->lineht<=pt.y; b++)
		p += NRUNE(b);
	for(; b<e && b->pt.y<=pt.y; b++){
		if(b->pt.x+b->wid > pt.x){
			if(b->nrune <= 0)
				break;
			/* the char under pt */
			x = b->pt.x;
			for(s=b->ptr; ; p++){
				if((r = *s) < Runeself)
					w = 1;
				else
					w = chartorune(&r, (char*)s);
				if(r == 0)
					drawerror(f->display, "end of string in frcharofpt");
				x += stringnwidth(BOXFONT(f, b), (char*)s, 1);
				s += w;
				if(x > pt.x)
					break;
			}
			break;
		}
		p += NRUNE(b);
	}
	return p;
}

static
Frbox*
nextline(Frame *f, Frbox *b)	/* the first box of the line after b's */
{
	Frbox *e;
	int y;

	e = f->box+f->nbox;
	for(y=b->pt.y; b<e && b->pt.y==y; b++)
		;
	return b;
}

int
fryofline(Frame *f, int n)
{
	Frbox *b, *e;
	int y;

	y = f->r.min.y;
	e = f->box+f->nbox;
	for(b=f->box; n>0 && b<e; n--){
		y += b->lineht;
		b = nextline(f, b);
	}
	return y + n*f->font->height;	/* lines below the text are as tall as the frame font */
}

int
frlineofy(Frame *f, int y)
{
	Frbox *b, *e;
	int n;

	y -= f->r.min.y;
	e = f->box+f->nbox;
	for(n=0,b=f->box; b<e; n++){
		if(y < b->lineht)
			return n;
		y -= b->lineht;
		b = nextline(f, b);
	}
	return n + y/f->font->height;
}

int
frtextlines(Frame *f)
{
	int h;

	h = f->font->height;
	/* round up to whole lines of the frame font's height */
	return (fryofline(f, f->nlines)-f->r.min.y+h-1)/h;
}
