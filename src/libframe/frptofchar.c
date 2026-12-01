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
				pt.x += stringnwidth(f->font, (char*)b->ptr, p);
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
		pt.y += f->font->height;
	}else
		pt.x += b->wid;
	return pt;
}

static
Point
_frgrid(Frame *f, Point p)
{
	p.y -= f->r.min.y;
	p.y -= p.y%f->font->height;
	p.y += f->r.min.y;
	if(p.x > f->r.max.x)
		p.x = f->r.max.x;
	return p;
}

ulong
frcharofpt(Frame *f, Point pt)
{
	int w, x;
	uchar *s;
	Frbox *b;
	ulong p;
	Rune r;

	pt = _frgrid(f, pt);
	p = 0;
	for(b=f->box; b<f->box+f->nbox && b->pt.y<=pt.y; b++){
		if(b->pt.y==pt.y && b->pt.x+b->wid>pt.x){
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
				x += stringnwidth(f->font, (char*)s, 1);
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
