f='<SCRATCH>/tree/tools/experiments/engine/v8_schedule.inc'
s=open(f).read()
def r(a,b,n=1):
    global s
    assert s.count(a)==n,(a,s.count(a)); s=s.replace(a,b)
r("        const auto nextUs = group.slotsUs + bf::slotUs(entry);","        const auto nextUs = group.slotsUs + bf::slotUs(entry) + (fixed ? uint32_t(x.guardUs) : 0u);")
r("            start += seconds(bf::slotUs(entry));","            start += seconds(bf::slotUs(entry)) + (fixed_ ? x.guardUs / 1e6 : 0);")
r("            frame <= anchor.lattice || micros(end - anchor.acceptedAt) >= kBeaconAnchorLifetimeUs)","            frame <= anchor.lattice || micros(end - anchor.acceptedAt) >= kBeaconAnchorLifetimeUs || end - anchor.acceptedAt >= x.anchorS)")
open(f,'w').write(s)
