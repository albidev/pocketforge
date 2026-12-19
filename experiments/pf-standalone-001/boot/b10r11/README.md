# B10 R11 — independent launch review

**Hold physical tracing.** Keep R6 on the experimental SanDisk. R1 and
R3 remain blocked. R11 only reads the lab Mac's decoded image. There is
no installer, startup script, USB probe or firmware change.

## What must own the relay?

The [R10 contract](../b10r10/README.md) needs a listener bound **before**
the first INIT_ENTER datagram. The producer never waits or retries.
An independent owner must either order the launch or keep a bounded
listener ready through the launch window. The listener starts a worker
only on the first valid event. The relay can close on either teardown
order or expire on idle and reap its own worker. R10 verified that
behavior under external supervision with simulated I/O. Its accelerated
timeouts cannot cover an arbitrary wait in the stock menu.

| Candidate | Relevant evidence | Disposition |
| --- | --- | --- |
| External lab supervisor | Host and stock-loader QEMU can order two processes and rebind after timeout | Offline control only. No equivalent owner established on H.OS |
| PID 1, rcS and rcK | [R6](../b10r6/INIT_FLOW.md) found FAT files matching factory bytes. Static loops use the same service list in opposite orders | Startup and shutdown timing cannot identify a game session. Preserve the service list and cubevol respawn |
| S41hcdaemon | One background command, no stop dispatch. No verified frontend launch contract | No evidence of single-instance ownership, child supervision or safe stop |
| S10mdev and USB arrival | Cold scan and hotplug setup. Device arrival can precede menu selection or follow the first marker | Cannot establish frontend readiness or exclusive USB ownership |
| Frontend scripts | A [separate R36SX trace](https://github.com/Witali/r36sx_disasm/blob/main/FIRMWARE_FINDINGS.md#frontend--app-startup-and-switching) observed icube.sh. [Local driver analysis](../../../../docs/HC1600_FIRMWARE_FINDINGS.md) found a different switching script reference | Check the exact names separately. No proof of local execution or safe switching. Never create an absent script |
| Autorun and core selection | [TreeFrogUI installation](https://github.com/tzubertowski/TreeFrogUI/blob/main/install.md) illustrates a content launch. Registry fields can describe what to load | No demonstrated opportunity to arm an independent listener before the core |
| Launch inside the diagnostic core | R1 executed a child, then Quit froze. R3 also froze before X | Rejected. Cause unresolved. Preserve the frontend process |

## Reproduce the inventory

Run `python3 -B test_routes.py` for synthetic fixtures only. Native Launcher
also runs these tests via the R10 host target. On the owner Mac run
`python3 -B routes.py` here with no arguments. The R5 helper attaches
`~/Projects/r36s-lab/decoded.img` read-only and detaches it before
printing the results. No Docker, sudo, physical media or gateway needed.

The reader checks the two factory registry fingerprints, the three startup
fingerprints and the observed S41 and hcdaemon digests. A mismatch stops
the scan. Share only the lines from `R11 REGISTRY` through the final PASS.
Keep the image, vendor content and configuration values private.

- Five fixed script paths are classified line by line, up to 32 nonblank,
  non-comment lines each. FG/BG flags describe simple command syntax.
  REF can also occur in quoted text. Unknown script names are counted.
- For nine candidate files with ELF magic, PATH_SUFFIX means the expected
  path followed by NUL, PATH_SPACE means a trailing space and TOKEN means
  a bounded name match. None establishes a call site. Other formats are
  skipped. Links, oversize files and missing paths remain distinct.
- Three XML paths produce allowlisted field counts and the presence of
  file and driver attributes on autorun elements. Values are suppressed.
  The mdev counts are substrings on non-comment rows. BOTH_IDS reports
  co-occurrence only. Missing tokens cannot exclude generic rules.

## Decision after the scan

A PASS confirms that the inventory finished. Record any missing, opaque
or unparsed inputs. If an exact local script and a referring component
are present, assess ordering and shutdown from the same build offline.
Otherwise leave the launch gate open and seek evidence of the actual
frontend parent and available interfaces before extending the relay.
A live trial would still need verified ownership, target memory headroom,
bounded recovery, explicit approval and rollback. Do not edit startup,
autorun, hotplug rules, services or catalogs to obtain evidence.
