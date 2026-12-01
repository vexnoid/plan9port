#include <u.h>
#include <libc.h>
#include <draw.h>
#include <mouse.h>
#include <frame.h>

static
int
remeasure(Frame *f, int n0, int n1)
{
	Frbox *b;
	int n, neww, changed;

	changed = 0;
	for(n=n0; n<n1; n++){
		b = &f->box[n];
		if(b->nrune < 0){
			if(b->bc != '\t')
				continue;
			/* a tab's minimum width is the font's space */
			neww = stringwidth(BOXFONT(f, b), " ");
			if(neww != b->minwid)
				changed = 1;
			b->minwid = neww;
			continue;
		}
		neww = stringwidth(BOXFONT(f, b), (char*)b->ptr);
		if(neww != b->wid)
			changed = 1;
		b->wid = neww;
	}
	return changed;
}

static
void
markup(Frame *f, ulong p0, ulong p1, Frmarkup *fg, Image *bg, int isfg)
{
	Frbox *b;
	Font *old, *new;
	int n0, n1, n, relayout, up;

	if(p1 > f->nchars)
		p1 = f->nchars;
	if(p0>=p1 || f->b==nil)
		return;
	if(f->p0 == f->p1)
		frtick(f, frptofchar(f, f->p0), 0);
	n0 = _frfindbox(f, 0, 0, p0);
	n1 = _frfindbox(f, n0, p0, p1);
	relayout = 0;
	for(n=n0; n<n1; n++){
		b = &f->box[n];
		if(!isfg){
			b->bg = bg;
			continue;
		}
		old = BOXFONT(f, b);
		up = BOXRAISE(f, b);
		b->fg = fg;
		new = BOXFONT(f, b);
		if(old->ascent!=new->ascent || old->height!=new->height || up!=BOXRAISE(f, b))
			relayout = 1;
	}
	/* only the font and baseline change widths or line heights */
	if(isfg && remeasure(f, n0, n1))
		relayout = 1;
	if(relayout){
		for(n=n0; n<n1; n++)
			f->box[n].pt.y = -1;	/* repaint with the new style */
		_frreflow(f, p0);
	}else{
		/* from the char before, whose cell holds overhang */
		_frrepaint(f, p0>0? p0-1 : 0, p1);
		_frclean(f);	/* merge boxes that now match */
		_frfixmargin(f);
	}
	if(f->p0 == f->p1)
		frtick(f, frptofchar(f, f->p0), 1);
}

void
frmarkupfg(Frame *f, ulong p0, ulong p1, Frmarkup *fg)
{
	markup(f, p0, p1, fg, nil, 1);
}

void
frmarkupbg(Frame *f, ulong p0, ulong p1, Image *bg)
{
	markup(f, p0, p1, nil, bg, 0);
}
