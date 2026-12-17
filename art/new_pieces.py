"""Create original piece artwork in two styles. No chess font is needed."""
from pathlib import Path
from textwrap import dedent
root=Path(__file__).resolve().parent
carved={
'P':'<circle cx="50" cy="28" r="12"/><path d="M42 39h16l-2 10c0 10 5 18 12 23H32c7-5 12-13 12-23z"/>',
'N':'<path d="M34 72c2-13 11-18 16-29L32 52l-10-6 16-18 5-13 11 9c16 0 27 15 24 31l-4 17z"/><circle cx="46" cy="33" r="2" class="mark"/><path d="M57 31c10 5 14 15 12 26" class="detail"/>',
'B':'<path d="M50 13c8 10 21 20 21 34 0 9-8 14-15 15l6 10H38l6-10c-7-1-15-6-15-15 0-13 13-24 21-34z"/><path d="M56 31L45 45" class="detail"/>',
'R':'<path d="M27 19h11v10h7V19h10v10h7V19h11v23l-9 7 2 23H34l2-23-9-7z"/><path d="M34 43h32M38 65h24" class="detail"/>',
'Q':'<path d="M22 31l12 18 7-27 9 25 9-25 7 27 12-18-9 37H31z"/><circle cx="21" cy="28" r="5"/><circle cx="41" cy="19" r="5"/><circle cx="59" cy="19" r="5"/><circle cx="79" cy="28" r="5"/><path d="M32 65h36" class="detail"/>',
'K':'<path d="M50 16v23M42 24h16" class="cross"/><path d="M50 43c9-12 25-10 28 2 2 8-4 16-11 25H33c-7-9-13-17-11-25 3-12 19-14 28-2z"/><path d="M36 61h28" class="detail"/>'}
geo={
'P':'<circle cx="50" cy="25" r="12"/><path d="M50 42l19 28H31z"/>',
'N':'<path d="M26 43l17-24h17l17 18v35H35l12-24-13 4z"/><circle cx="45" cy="33" r="2.5" class="mark"/><path d="M61 38l8 9v11" class="detail"/>',
'B':'<path d="M50 14l23 28-13 13 10 16H30l10-16-13-13z"/><path d="M56 31L44 44" class="detail"/>',
'R':'<path d="M26 23h12v10h6V23h12v10h6V23h12v22L64 55l6 17H30l6-17-10-10z"/><path d="M33 43h34" class="detail"/>',
'Q':'<path d="M25 32l13 12 12-23 12 23 13-12-8 39H33z"/><path d="M50 11l5 5-5 5-5-5zm-29 14l4 4-4 4-4-4zm58 0l4 4-4 4-4-4z"/>',
'K':'<path d="M50 14v24M41 22h18" class="cross"/><path d="M50 40L69 34l11 15-12 22H32L20 49l11-15z"/><path d="M36 61h28" class="detail"/>'}
for label,shapes in [('c',carved),('g',geo)]:
 for side in 'wb':
  fill,ink,trim=(('#fbedd0','#302420','#965e3c') if side=='w' else ('#321f19','#f1d4ab','#f0ac70')) if label=='c' else (('#eafbff','#153c48','#327691') if side=='w' else ('#173943','#cbebff','#68c1d6'))
  for t,shape in shapes.items():
   base='<rect x="27" y="72" width="46" height="10" rx="4"/><rect x="22" y="82" width="56" height="8" rx="3"/>' if label=='c' else '<path d="M26 74h48l7 14H19z"/>'
   out=f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100"><g fill="{fill}" stroke="{ink}" stroke-width="3.8" stroke-linecap="round" stroke-linejoin="round">{shape}{base}</g></svg>'
   out=out.replace('class="mark"',f'fill="{ink}" stroke="none"').replace('class="detail"',f'fill="none" stroke="{trim}" stroke-width="3.4"').replace('class="cross"',f'fill="none" stroke="{trim}" stroke-width="6"')
   (root/f'{label}{side}{t}.svg').write_text(out+'\n')
