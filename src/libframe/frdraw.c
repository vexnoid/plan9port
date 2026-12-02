#include <u.h>
#include <libc.h>
#include <draw.h>
#include <mouse.h>
#include <frame.h>

typedef struct Frdamage Frdamage;
struct Frdamage		/* what a layout changed on the screen */
{
	int	ybot;		/* everything above this y may have changed */
	int	dy;		/* if not 0, the lines from ytail down only moved by dy */
	int	ytail;
};

static Image*
_frbg(Frame *f, Frbox *b, Image *back)
{
	/* a box's own background shows only where the frame's would */
	return (back==f->cols[BACK] && b->bg!=nil)? b->bg : back;
}

static Image*
_frfg(Frbox *b, Image *text)
{
	return (b->fg!=nil && b->fg->col!=nil)? b->fg->col : text;
}

static void
fill(Frame *f, Rectangle r, Image *col)
{
	if(rectclip(&r, f->r))
		draw(f->b, r, col, nil, r.min);
}

static void
boxtext(Frame *f, Frbox *b, Point pt, char *s, int nr, Image *text, Image *back, Rectangle r)
{
	Font *ft;

	ft = BOXFONT(f, b);
	pt.y += b->lineasc - ft->ascent - BOXRAISE(f, b);	/* pt is the line's; align baselines */
	_string(f->b, pt, _frfg(b, text), ZP, ft, s, nil, nr, r, back, ZP, SoverD);
}

static void
boxrules(Frame *f, Frbox *b, Point pt, int w)
{
	Font *ft;
	int i, th, y, ry;

	if(b->fg==nil || (b->nrune<0 && b->bc=='\n'))	/* newline runs off the edge */
		return;
	th = scalesize(f->display, 1);
	ft = BOXFONT(f, b);
	y = pt.y + b->lineasc - ft->ascent - BOXRAISE(f, b);
	for(i=0; i<FRNRULE; i++)
		if(b->fg->rule[i] != nil){
			ry = y + (ft->height-th)*i/(FRUNDER-FROVER);	/* top, middle, bottom */
			fill(f, Rect(pt.x, ry, pt.x+w, ry+th), b->fg->rule[i]);
		}
}

static int
nbytes(char *s0, int nr)
{
	char *s;
	Rune r;

	s = s0;
	while(--nr >= 0)
		s += chartorune(&r, s);
	return s-s0;
}

void
frdrawsel(Frame *f, Point pt, ulong p0, ulong p1, int issel)
{
	Image *back, *text;

	if(f->ticked)
		frtick(f, frptofchar(f, f->p0), 0);

	if(p0 == p1){
		frtick(f, pt, issel);
		return;
	}

	if(issel){
		back = f->cols[HIGH];
		text = f->cols[HTEXT];
	}else{
		back = f->cols[BACK];
		text = f->cols[TEXT];
	}

	frdrawsel0(f, pt, p0, p1, back, text);
}

Point
frdrawsel0(Frame *f, Point pt, ulong p0, ulong p1, Image *back, Image *text)
{
	Frbox *b, *bx;
	int nb, nr, w, trim;
	Point qt;
	uint p;
	char *ptr;
	Rectangle r;
	Image *bcol, *tcol;

	if(p0 > p1)
		sysfatal("libframe: frdrawsel0 p0=%lud > p1=%lud", p0, p1);

	p = 0;
	b = f->box;
	trim = 0;
	/* clip at the start of the fill, or glyphs darken */
	r = f->r;
	r.min.x = pt.x;
	for(nb=0; nb<f->nbox && p<p1; nb++){
		nr = b->nrune;
		if(nr < 0)
			nr = 1;
		if(p+nr <= p0)
			goto Continue;
		bcol = _frbg(f, b, back);
		if(p >= p0){
			qt = pt;
			pt = b->pt;
			/* fill in the end of a wrapped line */
			if(pt.y > qt.y){
				fill(f, Rect(qt.x, qt.y, f->r.max.x, pt.y), nb>0? _frbg(f, b-1, back) : back);
				r.min.x = f->r.min.x;
			}
		}
		ptr = (char*)b->ptr;
		if(p < p0){	/* beginning of region: advance into box */
			ptr += nbytes(ptr, p0-p);
			nr -= (p0-p);
			p = p0;
		}
		trim = 0;
		if(p+nr > p1){	/* end of region: trim box */
			nr -= (p+nr)-p1;
			trim = 1;
		}
		if(b->nrune<0 || nr==b->nrune)
			w = b->wid;
		else
			w = stringnwidth(BOXFONT(f, b), ptr, nr);
		fill(f, Rect(pt.x, pt.y, pt.x+w, pt.y+b->lineht), bcol);
		if(b->nrune >= 0)
			boxtext(f, b, pt, ptr, nr, text, bcol, r);
		boxrules(f, b, pt, w);
		pt.x += w;
	    Continue:
		b++;
		p += nr;
	}
	/* fill erased the overhang of the char after p1 */
	if(p1>p0 && (trim || b<f->box+f->nbox && b->nrune>0)){
		if(trim){
			ptr += nbytes(ptr, nr);
			bx = b-1;
			qt = pt;
		}else{
			qt = b->pt;
			ptr = (char*)b->ptr;
			bx = b;
		}
		if(qt.y == pt.y){
			r.max.x = pt.x;
			r.min.y = pt.y;
			r.max.y = pt.y+bx->lineht;
			if(r.max.y > f->r.max.y)
				r.max.y = f->r.max.y;
			tcol = p1>=f->p0 && p1<f->p1? f->cols[HTEXT] : f->cols[TEXT];
			boxtext(f, bx, pt, ptr, 1, tcol, nil, r);
		}
	}
	/* if this is end of last plain text box on wrapped line, fill to end of line */
	if(p1>p0 &&  b>f->box && b<f->box+f->nbox && b[-1].nrune>0 && !trim){
		if(b->pt.y > pt.y){
			fill(f, Rect(pt.x, pt.y, f->r.max.x, b->pt.y), _frbg(f, b-1, back));
			pt = b->pt;
		}
	}
	return pt;
}

void
frredraw(Frame *f)
{
	int ticked;
	Point pt;

	if(f->p0 == f->p1){
		ticked = f->ticked;
		if(ticked)
			frtick(f, frptofchar(f, f->p0), 0);
		frdrawsel0(f, frptofchar(f, 0), 0, f->nchars, f->cols[BACK], f->cols[TEXT]);
		_frfixmargin(f);
		if(ticked)
			frtick(f, frptofchar(f, f->p0), 1);
		return;
	}

	pt = frptofchar(f, 0);
	pt = frdrawsel0(f, pt, 0, f->p0, f->cols[BACK], f->cols[TEXT]);
	pt = frdrawsel0(f, pt, f->p0, f->p1, f->cols[HIGH], f->cols[HTEXT]);
	pt = frdrawsel0(f, pt, f->p1, f->nchars, f->cols[BACK], f->cols[TEXT]);
	_frfixmargin(f);
}

void
_frrepaint(Frame *f, ulong q0, ulong q1)
{
	Point pt;
	ulong p0, p1;

	if(q1 > f->nchars)
		q1 = f->nchars;
	if(q0 >= q1)
		return;
	p0 = f->p0;
	if(p0 < q0)
		p0 = q0;
	if(p0 > q1)
		p0 = q1;
	p1 = f->p1;
	if(p1 < p0)
		p1 = p0;
	if(p1 > q1)
		p1 = q1;
	pt = frptofchar(f, q0);
	pt = frdrawsel0(f, pt, q0, p0, f->cols[BACK], f->cols[TEXT]);
	pt = frdrawsel0(f, pt, p0, p1, f->cols[HIGH], f->cols[HTEXT]);
	frdrawsel0(f, pt, p1, q1, f->cols[BACK], f->cols[TEXT]);
}

void
_frfixmargin(Frame *f)
{
	Frbox *b;
	Point pt;
	Rectangle lr, rr;
	int nb, h, ticked;

	if((f->lmargin<=0 && f->rmargin<=0) || f->b==nil || f->noredraw)
		return;
	ticked = f->ticked;	/* the tick can lie in the left margin */
	if(ticked)
		frtick(f, frptofchar(f, f->p0), 0);
	/* ordinary drawing never touches the margins */
	lr = f->r;
	lr.max.x = lr.min.x;
	lr.min.x -= f->lmargin;
	draw(f->b, lr, f->cols[BACK], nil, ZP);
	rr = f->r;
	rr.min.x = rr.max.x;
	rr.max.x += f->rmargin;
	draw(f->b, rr, f->cols[BACK], nil, ZP);
	/* overhang is in the box's own color, even beside a selection */
	for(nb=0,b=f->box; nb<f->nbox; nb++,b++){
		pt = b->pt;
		if(pt.y >= f->r.max.y)
			break;
		if(b->nrune > 0){
			h = b->lineht;
			if(pt.y+h > f->r.max.y)
				h = f->r.max.y-pt.y;
			if(pt.x < f->r.min.x+f->lmargin)
				boxtext(f, b, pt, (char*)b->ptr, 1<<24, f->cols[TEXT], nil,
					Rect(lr.min.x, pt.y, lr.max.x, pt.y+h));
			if(pt.x+b->wid+f->rmargin > f->r.max.x)
				boxtext(f, b, pt, (char*)b->ptr, 1<<24, f->cols[TEXT], nil,
					Rect(rr.min.x, pt.y, rr.max.x, pt.y+h));
		}
	}
	/* the server flushes only the area a string names, not its overhang */
	draw(f->b, lr, f->b, nil, lr.min);
	draw(f->b, rr, f->b, nil, rr.min);
	if(ticked)
		frtick(f, frptofchar(f, f->p0), 1);
}

static void
_frtick(Frame *f, Point pt, int ticked)
{
	Rectangle r;
	Frbox *b;
	int ht;

	if(f->ticked==ticked || f->tick==0 || !ptinrect(pt, f->r))
		return;
	if(ticked){	/* as tall as its line; erasing uses what was saved */
		ht = f->font->height;
		for(b=f->box; b<f->box+f->nbox; b++)
			if(b->pt.y == pt.y){
				ht = b->lineht;
				break;
			}
		if(Dy(f->tick->r) != ht){
			_frtickalloc(f, ht);
			if(f->tick == nil)
				return;
		}
	}
	pt.x -= f->tickscale;	/* looks best just left of where requested */
	r = Rect(pt.x, pt.y, pt.x+Dx(f->tick->r), pt.y+Dy(f->tick->r));
	/* can go into left border but not right */
	if(r.max.x > f->r.max.x)
		r.max.x = f->r.max.x;
	if(r.max.y > f->r.max.y)
		r.max.y = f->r.max.y;
	if(ticked){
		draw(f->tickback, f->tickback->r, f->b, nil, pt);
		draw(f->b, r, f->tick, nil, ZP);
	}else
		draw(f->b, r, f->tickback, nil, ZP);
	f->ticked = ticked;
}

void
frtick(Frame *f, Point pt, int ticked)
{
	if(f->tickscale != scalesize(f->display, 1)) {
		if(f->ticked)
			_frtick(f, pt, 0);
		frinittick(f);
	}
	_frtick(f, pt, ticked);
}

static int
setline(Frame *f, int n0, int n1, int asc, int desc)	/* boxes n0 to n1-1 share a line; 1 if it changed */
{
	Frbox *b;
	int changed;

	changed = 0;
	for(; n0<n1; n0++){
		b = &f->box[n0];
		if(b->lineasc!=asc || b->lineht!=asc+desc)
			changed = 1;
		b->lineasc = asc;
		b->lineht = asc+desc;
	}
	return changed;
}

enum { Unlike = 1<<20 };	/* the dy of a line whose boxes did not all move alike */

static void
closeline(Frame *f, Frdamage *d, int n0, int n1, int y, int asc, int desc, int dy)
{
	int changed;

	if(n0 >= n1)
		return;
	changed = setline(f, n0, n1, asc, desc);
	if(!changed && dy!=0 && dy!=Unlike && (d->dy==0 || d->dy==dy)){
		/* only moved: part of the lines that can be copied */
		if(d->dy == 0){
			d->dy = dy;
			d->ytail = y;
		}
		return;
	}
	d->dy = 0;
	if(changed || dy!=0)
		d->ybot = y+asc+desc;
}

static void
_frlayout(Frame *f, Frdamage *d)
{
	Frbox *b;
	Font *ft;
	Point pt;
	int nb, n, ls, nl, asc, desc, brk, dy, dropped, up;

	/* wrap, splitting boxes that don't fit and dropping what the bottom pushes off */
	pt = f->r.min;
	ls = nl = brk = dy = dropped = 0;
	memset(d, 0, sizeof *d);
	asc = f->font->ascent;
	desc = f->font->height-asc;
	for(nb=0; nb<f->nbox; nb++){
		b = &f->box[nb];
		if(brk || _frcanfit(f, pt, b)==0){	/* a new line; the old one has its height */
			closeline(f, d, ls, nb, pt.y, asc, desc, dy);
			dy = 0;
			pt.x = f->r.min.x;
			pt.y += asc+desc;
			ls = nb;
			asc = f->font->ascent;
			desc = f->font->height-asc;
			brk = 0;
		}
		if(pt.y >= f->r.max.y){
			f->nchars -= _frstrlen(f, nb);
			_frdelbox(f, nb, f->nbox-1);
			dropped = 1;
			break;
		}
		/* a box not on the screen yet has y < 0 */
		if(b->pt.y<0 || b->pt.x!=pt.x || (nb>ls && dy!=pt.y-b->pt.y))
			dy = Unlike;
		else if(nb == ls)
			dy = pt.y-b->pt.y;
		b->pt = pt;
		if(nb == ls)
			nl++;
		if(b->nrune > 0){
			n = _frcanfit(f, pt, b);
			if(n == 0)
				break;
			if(n != b->nrune){
				_frsplitbox(f, nb, n);
				f->box[nb+1].pt.y = -1;
				b = &f->box[nb];
			}
		}else if(b->bc != '\n')
			_frnewwid(f, pt, b);
		ft = BOXFONT(f, b);
		up = BOXRAISE(f, b);
		if(ft->ascent+up > asc)
			asc = ft->ascent+up;
		if(ft->height-ft->ascent-up > desc)
			desc = ft->height-ft->ascent-up;
		if(b->nrune<0 && b->bc=='\n')
			brk = 1;
		else
			pt.x += b->wid;
	}
	closeline(f, d, ls, f->nbox, pt.y, asc, desc, dy);
	/* the last line may have been taller, so what is below it is unknown */
	if(d->dy==0 && (dropped || nl!=f->nlines || dy!=0))
		d->ybot = f->r.max.y;
	if(brk){
		pt.x = f->r.min.x;
		pt.y += asc+desc;
	}
	f->nlines = nl;
	f->lastlinefull = pt.y >= f->r.max.y;
}

static void
repaint(Frame *f, int y0, int y1)	/* clear the lines from y0 to y1 and draw their text */
{
	Rectangle r;

	r = f->r;
	r.min.y = y0;
	if(y1 < r.max.y)
		r.max.y = y1;
	if(r.min.y >= r.max.y)
		return;
	draw(f->b, r, f->cols[BACK], nil, ZP);
	_frrepaint(f, frcharofpt(f, Pt(f->r.min.x, y0)),
		y1<f->r.max.y? frcharofpt(f, Pt(f->r.min.x, y1)) : f->nchars);
}

void
_frreflow(Frame *f, ulong p)
{
	Frdamage d;
	Frbox *b;
	int y0, y1, yend, ybtail;

	_frlayout(f, &d);
	_frclean(f);
	if(f->p0 > f->nchars)
		f->p0 = f->nchars;
	if(f->p1 > f->nchars)
		f->p1 = f->nchars;
	if(f->noredraw)
		return;
	if(p > f->nchars)
		p = f->nchars;
	/* lines above the one holding the char before p keep their place */
	y0 = frptofchar(f, p>0? p-1 : 0).y;
	if(d.dy != 0){
		b = &f->box[f->nbox-1];
		ybtail = b->pt.y+b->lineht;
		yend = ybtail;
		if(yend>f->r.max.y || yend-d.dy>f->r.max.y)
			yend = b->pt.y;	/* a line hangs off the bottom, and past it is not ours to copy */
		if(y0>d.ytail || (y0==d.ytail && p>0) || yend<=d.ytail){
			d.dy = 0;	/* the changes reach into them */
			d.ybot = f->r.max.y;
		}
	}
	if(d.dy != 0){
		/* the lines below the changes only moved: copy them */
		draw(f->b, Rect(f->r.min.x, d.ytail, f->r.max.x, yend), f->b, nil, Pt(f->r.min.x, d.ytail-d.dy));
		repaint(f, y0, d.ytail);
		/* what the copy left at the bottom, and the line cut off by it */
		if(d.dy<0 || yend<ybtail)
			repaint(f, yend, f->r.max.y);
	}else{
		/* the line at p loses text there even if no box on it moves */
		y1 = fryofline(f, frlineofy(f, frptofchar(f, p).y)+1);
		if(d.ybot > y1)
			y1 = d.ybot;
		repaint(f, y0, y1);
	}
	_frfixmargin(f);
}

int
_frstrlen(Frame *f, int nb)
{
	int n;

	for(n=0; nb<f->nbox; nb++)
		n += NRUNE(&f->box[nb]);
	return n;
}
