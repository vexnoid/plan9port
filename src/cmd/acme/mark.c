#include <u.h>
#include <libc.h>
#include <draw.h>
#include <thread.h>
#include <cursor.h>
#include <mouse.h>
#include <keyboard.h>
#include <frame.h>
#include <fcall.h>
#include <plumb.h>
#include <libsec.h>
#include "dat.h"
#include "fns.h"

extern char Ebadctl[];

static Font*
lookupfont(char *name)
{
	Reffont *r;

	r = rfget(FALSE, FALSE, FALSE, name);
	if(r == nil)
		return nil;
	incref(&r->ref);	/* Frmarkups point at it, so it is never closed */
	return r->f;
}

typedef struct Colorcache Colorcache;
struct Colorcache
{
	ulong		rgba;
	Image		*i;
	Colorcache	*next;
};
static Colorcache *colorcache;

static Image*
lookupcolor(ulong rgb)
{
	Colorcache *c;
	ulong rgba;

	rgba = (rgb<<8) | 0xFF;
	for(c=colorcache; c; c=c->next)
		if(c->rgba == rgba)
			return c->i;
	c = emalloc(sizeof(Colorcache));
	c->i = allocimage(display, Rect(0,0,1,1), screen->chan, 1, rgba);
	if(c->i == nil){
		free(c);
		return nil;
	}
	c->rgba = rgba;
	c->next = colorcache;
	colorcache = c;
	return c->i;
}

static ulong
colorrgb(Image *img)
{
	Colorcache *c;

	for(c=colorcache; c->i!=img; c=c->next)	/* img came from lookupcolor */
		;
	return c->rgba>>8;
}

typedef struct Frmarkupcache Frmarkupcache;
struct Frmarkupcache
{
	Frmarkup	fm;
	Frmarkupcache	*next;
};
static Frmarkupcache *frmarkupcache;

static int
frmarkupeq(Frmarkup *a, Frmarkup *b)	/* not memcmp: there is padding */
{
	return a->font==b->font && a->col==b->col && a->baseline==b->baseline
		&& memcmp(a->rule, b->rule, sizeof a->rule)==0;
}

static Frmarkup*
lookupfrmarkup(Frmarkup *m)
{
	Frmarkupcache *c;
	static Frmarkup none;

	if(frmarkupeq(m, &none))	/* "no override" is not a miss */
		return nil;
	/* intern, so equal markup shares one pointer and frame boxes can merge */
	for(c=frmarkupcache; c; c=c->next)
		if(frmarkupeq(&c->fm, m))
			return &c->fm;
	c = emalloc(sizeof(Frmarkupcache));
	c->fm = *m;
	c->next = frmarkupcache;
	frmarkupcache = c;
	return &c->fm;
}

static Span**
spanfind(Spans *l, uint p)
{
	Span *s, *prev, **pp;

	prev = nil;
	pp = &l->head;
	/* resume after the last span passed, so in-order access doesn't rescan */
	if(l->cur!=nil && l->cur->q1<=p){
		prev = l->cur;
		pp = &prev->next;
	}
	/* lists are sorted and disjoint; stop at the first span ending after p */
	while((s = *pp)!=nil && s->q1<=p){
		prev = s;
		pp = &s->next;
	}
	l->cur = prev;
	return pp;
}

static void
spanset(Spans *l, uint q0, uint q1, void *v)
{
	Span *s, *r, *prev, **pp;

	if(q0 >= q1)
		return;
	pp = spanfind(l, q0);
	prev = l->cur;	/* the span before pp, if any */
	s = *pp;
	if(s!=nil && s->q0<q0){
		if(s->q1 > q1){
			r = emalloc(sizeof(Span));
			*r = *s;
			r->q0 = q1;
			s->next = r;
		}
		s->q1 = q0;
		prev = s;
		pp = &s->next;
		s = *pp;
	}
	while(s!=nil && s->q1<=q1){
		*pp = s->next;
		free(s);
		s = *pp;
	}
	if(s!=nil && s->q0<q1)
		s->q0 = q1;
	/* nil v just clears the range */
	if(v == nil)
		return;
	/* neighbors with the same markup are joined, so spans don't pile up */
	if(prev!=nil && prev->q1==q0 && prev->v==v)
		prev->q1 = q1;
	else{
		r = emalloc(sizeof(Span));
		r->q0 = q0;
		r->q1 = q1;
		r->v = v;
		r->next = s;
		*pp = r;
		prev = r;
	}
	if(s!=nil && s->q0==q1 && s->v==v){
		prev->q1 = s->q1;
		prev->next = s->next;
		free(s);
	}
}

static void*
spanat(Spans *l, uint p, uint *nextp)
{
	Span *s;

	s = *spanfind(l, p);
	/* nextp is where the markup next changes */
	if(s==nil || s->q0>p){
		*nextp = s!=nil? s->q0 : Infinity;
		return nil;
	}
	*nextp = s->q1;
	return s->v;
}

static void
spanins(Spans *l, uint q0, uint n)
{
	Span *s;

	for(s=l->head; s; s=s->next){
		if(q0 <= s->q0){
			s->q0 += n;
			s->q1 += n;
		}else if(q0 <= s->q1)	/* a span ending at q0 grows */
			s->q1 += n;
	}
}

static void
spandel(Spans *l, uint q0, uint q1)
{
	Span *s, *prev, **pp;
	uint n;

	l->cur = nil;	/* spans are about to be freed */
	prev = nil;
	pp = &l->head;
	n = q1-q0;
	while((s = *pp) != nil){
		if(q0 < s->q0)
			s->q0 -= min(n, s->q0-q0);
		if(q0 < s->q1)
			s->q1 -= min(n, s->q1-q0);
		if(prev!=nil && prev->q1==s->q0 && prev->v==s->v){
			prev->q1 = s->q1;	/* the deletion made them neighbors */
			s->q1 = s->q0;
		}
		if(s->q0 == s->q1){
			*pp = s->next;
			free(s);
		}else{
			prev = s;
			pp = &s->next;
		}
	}
}

void
filemarkupinherit(File *f, uint p, Frmarkup **fgp, Image **bgp)
{
	uint next;

	*fgp = nil;
	*bgp = nil;
	if(p == 0)
		return;
	*fgp = spanat(&f->fgspans, p-1, &next);
	*bgp = spanat(&f->bgspans, p-1, &next);
}

void
filemarkupins(File *f, uint q0, uint n)
{
	spanins(&f->fgspans, q0, n);
	spanins(&f->bgspans, q0, n);
}

void
filemarkupdel(File *f, uint q0, uint q1)
{
	spandel(&f->fgspans, q0, q1);
	spandel(&f->bgspans, q0, q1);
}

Frmarkup*
filemarkupfgat(File *f, uint p, uint *nextp)
{
	return spanat(&f->fgspans, p, nextp);
}

Image*
filemarkupbgat(File *f, uint p, uint *nextp)
{
	return spanat(&f->bgspans, p, nextp);
}

void
filemarkupfree(File *f)
{
	filemarkupdel(f, 0, Infinity);
}

static ulong
frameoff(Text *t, ulong q)
{
	return q>t->org? q-t->org : 0;
}

static void
filemarkupsetfg(File *f, ulong q0, ulong q1, Frmarkup *fg)
{
	Text *t;
	ulong n;
	int i;

	/* the frame forgets scrolled-out boxes, so the spans are kept here too */
	spanset(&f->fgspans, q0, q1, fg);
	for(i=0; i<f->ntext; i++){
		t = f->text[i];
		n = t->fr.nchars;
		frmarkupfg(&t->fr, frameoff(t, q0), frameoff(t, q1), fg);
		/* a new font or baseline can change how much text fits */
		if(t->fr.nchars!=n || (!t->fr.lastlinefull && t->org+t->fr.nchars<f->b.nc)){
			textfill(t);
			textscrdraw(t);
			textsetselect(t, t->q0, t->q1);
		}
	}
}

enum	/* the attribute a command names */
{
	Mfg,
	Mfont,
	Mbaseline,
	Mrules,
	Mrule,	/* one rule: Mrule+FROVER and so on */
};

enum	/* baseline over and under, in percent of the window font's height */
{
	Raise = 40,
	Lower = 20,
};

static char *rulename[FRNRULE] = { "over", "through", "under" };

static void
setattr(Frmarkup *m, int attr, Frmarkup *v)
{
	switch(attr){
	case Mfg:
		m->col = v->col;
		break;
	case Mfont:
		m->font = v->font;
		break;
	case Mbaseline:
		m->baseline = v->baseline;
		break;
	case Mrules:
		memmove(m->rule, v->rule, sizeof m->rule);
		break;
	default:
		m->rule[attr-Mrule] = v->rule[attr-Mrule];
		break;
	}
}

static void
filemarkupchangefg(File *f, uint q0, uint q1, int attr, Frmarkup *v)
{
	Frmarkup *cur, *new, m;
	uint q, next;

	for(q=q0; q<q1; q=next){
		cur = filemarkupfgat(f, q, &next);
		if(next > q1)
			next = q1;
		memset(&m, 0, sizeof m);
		if(cur != nil)
			m = *cur;
		setattr(&m, attr, v);
		new = lookupfrmarkup(&m);
		if(new != cur)	/* don't repaint what stays the same */
			filemarkupsetfg(f, q, next, new);
	}
}

static void
filemarkupsetbg(File *f, ulong q0, ulong q1, Image *bg)
{
	Text *t;
	int i;

	spanset(&f->bgspans, q0, q1, bg);
	for(i=0; i<f->ntext; i++){
		t = f->text[i];
		frmarkupbg(&t->fr, frameoff(t, q0), frameoff(t, q1), bg);
	}
}

static int
parsecolor(char *s, Image **ip)
{
	if(strcmp(s, "none") == 0){
		*ip = nil;
		return 1;
	}
	if(strlen(s)!=6 || strspn(s, "0123456789abcdefABCDEF")!=6)
		return 0;
	*ip = lookupcolor(strtoul(s, nil, 16));
	return *ip != nil;
}

char*
markupcmd(Window *w, char *line)
{
	char *av[6], *end;
	int nf, attr, i;
	Frmarkup v;
	Image *bg;
	ulong q0, q1, nc;

	nf = tokenize(line, av, nelem(av));
	if(nf == 0)
		return nil;
	/* rule alone also names a position */
	if(nf!=4 && !(nf==5 && strcmp(av[0], "rule")==0))
		return Ebadctl;
	q0 = strtoul(av[1], &end, 10);
	if(end==av[1] || *end!='\0')
		return Ebadctl;
	q1 = strtoul(av[2], &end, 10);
	if(end==av[2] || *end!='\0')
		return Ebadctl;
	if(q0 > q1)
		return Ebadctl;
	nc = w->body.file->b.nc;
	if(q0 > nc)
		q0 = nc;
	if(q1 > nc)
		q1 = nc;

	if(strcmp(av[0], "bg") == 0){
		if(!parsecolor(av[3], &bg))
			return "bad color";
		filemarkupsetbg(w->body.file, q0, q1, bg);
		return nil;
	}
	memset(&v, 0, sizeof v);	/* none */
	if(strcmp(av[0], "fg") == 0){
		attr = Mfg;
		if(!parsecolor(av[3], &v.col))
			return "bad color";
	}else if(strcmp(av[0], "baseline") == 0){
		attr = Mbaseline;
		if(strcmp(av[3], "over") == 0)
			v.baseline = Raise;
		else if(strcmp(av[3], "under") == 0)
			v.baseline = -Lower;
		else if(strcmp(av[3], "none") != 0)
			return "bad baseline";
	}else if(strcmp(av[0], "rule") == 0){
		if(nf == 4){	/* all of them */
			attr = Mrules;
			if(strcmp(av[3], "none") != 0)
				return Ebadctl;
		}else{
			for(i=0; i<FRNRULE && strcmp(av[3], rulename[i])!=0; i++)
				;
			if(i == FRNRULE)
				return "bad position";
			attr = Mrule+i;
			if(!parsecolor(av[4], &v.rule[i]))
				return "bad color";
		}
	}else if(strcmp(av[0], "font") == 0){
		attr = Mfont;
		if(strcmp(av[3], "none") != 0){
			v.font = lookupfont(av[3]);
			if(v.font == nil)
				return "can't open font";
		}
	}else
		return Ebadctl;
	filemarkupchangefg(w->body.file, q0, q1, attr, &v);
	return nil;
}

char*
filemarkupdump(File *f, int *np)
{
	Span *s;
	Frmarkup *m;
	Fmt fmt;
	char *b;
	int i;

	/* written in the syntax markupcmd reads */
	fmtstrinit(&fmt);
	for(s=f->fgspans.head; s; s=s->next){
		m = s->v;
		if(m->font != nil)
			fmtprint(&fmt, "font %ud %ud %q\n", s->q0, s->q1, m->font->name);
		if(m->col != nil)
			fmtprint(&fmt, "fg %ud %ud %06lux\n", s->q0, s->q1, colorrgb(m->col));
		if(m->baseline != 0)
			fmtprint(&fmt, "baseline %ud %ud %s\n", s->q0, s->q1,
				m->baseline>0? "over" : "under");
		for(i=0; i<FRNRULE; i++)
			if(m->rule[i] != nil)
				fmtprint(&fmt, "rule %ud %ud %s %06lux\n", s->q0, s->q1,
					rulename[i], colorrgb(m->rule[i]));
	}
	for(s=f->bgspans.head; s; s=s->next)
		fmtprint(&fmt, "bg %ud %ud %06lux\n", s->q0, s->q1, colorrgb(s->v));
	b = fmtstrflush(&fmt);
	*np = strlen(b);
	return b;	/* caller frees */
}
