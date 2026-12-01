#include <u.h>
#include <libc.h>
#include <draw.h>
#include <mouse.h>
#include <frame.h>

int
frdelete(Frame *f, ulong p0, ulong p1)
{
	int n0, n1, nl;

	if(p0>=f->nchars || p0==p1 || f->b==nil)
		return 0;
	if(p1 > f->nchars)
		p1 = f->nchars;
	if(f->p0 == f->p1)
		frtick(f, frptofchar(f, f->p0), 0);
	nl = f->nlines;
	n0 = _frfindbox(f, 0, 0, p0);
	n1 = _frfindbox(f, n0, p0, p1);
	_frdelbox(f, n0, n1-1);
	if(f->p1 > p1)
		f->p1 -= p1-p0;
	else if(f->p1 > p0)
		f->p1 = p0;
	if(f->p0 > p1)
		f->p0 -= p1-p0;
	else if(f->p0 > p0)
		f->p0 = p0;
	f->nchars -= p1-p0;
	f->modified = 1;
	_frreflow(f, p0);
	if(f->p0 == f->p1)
		frtick(f, frptofchar(f, f->p0), 1);
	return nl - f->nlines;
}
