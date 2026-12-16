# Dispatch model

GitHub searches on 2026-12-15 for `technician scheduling` found dispatch apps
including [FieldFlow](https://github.com/becamos97/FieldFlow). Searches for
`calendar fragmentation revenue` and `appointment scheduling technician travel`
returned no matches. This limited comparison does not establish uniqueness.
SlotMosaic measures lost short intervals and invoice value against a reproducible
first-fit calendar for the same demand.

## Feasibility

One local day, integer minutes, half-open service intervals. The start must
fall inside the inclusive arrival window. A technician must hold the required
skill and finish within the shift. For each consecutive pair reserve the directed
matrix entry immediately before the next service. No depot leg, breaks or
return trip. Travel can be asymmetric. The first visit starts in its zone.
Jobs are optional and indivisible. All appointments can move or be dropped.

A gap is residual time between visits after travel. Count it as an orphan
if strictly positive and shorter than the shortest requested service.
This conservative measure excludes shift edges and longer gaps blocked by
skills or windows. Gap reduction can be negative. Utilization divides booked
service minutes by all staffed minutes. Invoice value excludes costs, demand
uncertainty and collection risk.

## Search

Compare integer cents first, then service minutes, then fewer orphan minutes.
First fit processes file order, testing technicians and insertion positions in
order without moving booked starts. The alternative seeds routes by decreasing
cents per minute (cross multiplication), allowing later visits to slide.
Keep the better schedule and try inserting unassigned jobs or exchanging one
for one under strict score improvement.

For up to 12 jobs enumerate ordered subsets per technician with a used mask.
A branch can close the current lane at any point. Left shift each route to its
earliest feasible starts. By induction this cannot delay a successor, so every
feasible route order is represented. The sum of remaining values reachable by a skilled technician ignoring travel bounds extra
revenue. Prune only strictly inferior bounds. After 200,000 nodes return the
best incumbent as heuristic. Only completed searches certify maximum revenue
and then minutes. Gap tie-breaking applies to earliest schedules and the
incumbent, without optimizing deliberate waits. Stable traversal resolves ties.

For n jobs, t technicians, z zones and at most s skills per technician, interval
storage takes O(n+t+ts+z²). The heuristic tries O(n(n+t)) edits with O(ns+t)
work per edit, plus O(n log n) sorting. An uncapped search has at most
O((n+t) n! binomial(n+t,t)) nodes (ordered subsets and lane separators).
Per node allow O(nt(s+1)+t) work. The recursion mutates a shared calendar and
backtracks in O(n+t) stack space. Input limits bound cents totals and density
products within signed 64-bit range.
