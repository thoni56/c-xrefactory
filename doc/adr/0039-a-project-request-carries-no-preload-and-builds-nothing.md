# A project request carries no preload and builds nothing

Date: 2026-12-21

## Status

Implemented (2026-12-22)

Accepted (2026-12-22)

Amends [ADR-0030](0030-opening-a-project-and-asking-about-a-file-are-separate.md): its
amendment of 2026-11-20 let the query carry the preloads, and this takes that back

## Deciders

Thomas Nilefalk (maintainer)

## Terms

The words follow LSP.

- **Request**: a message from the client that the server answers. The sync mark ends the
  answer. A request asks for one operation.
- **Operation**: what a request asks for, e.g. Push or `-openproject`. In the code it is
  `options.serverOperation`, an `OP_` value.
- **Notification**: a message from the client that the server does not answer. `-exit` is
  the only one today.
- **Project request**: a request whose answer is read from the project and the server,
  i.e. the config, the paths and the server's own state. It reads no references.
- **Code request**: a request whose answer reads references, e.g. Push, completion or a
  refactoring.

Inside a request the server can also send notifications, i.e. progress and log messages,
and requests of its own, e.g. `ppcAskConfirmation()`. Both are part of the answer.

## Where it fits

The shape (`doc/docs/08-algorithms.adoc`, "The Shape It Converges To") is the flow of a
code request. This ADR takes the project requests out of it. They belong to no line of
the shape.

## Problem Statement and Context

_In the context of_
- the protocol chapter's P1, every request sends a `-preload` for every modified buffer,
  and P2, a held file that a request does not send is released,
- `callServer()` (`src/server.c`) running CHANGED, SCAN, REMOVE, GOAL and BUILD for every
  request, whatever it asks,

_facing the fact that_
- "P1 and P2 together mean that no request is free of side effects" (14-protocol),
- `-get-membership` sends no preload, so it releases every held file. The next code
  request sends them again, and sees each one as a change,
- ADR-0030 called the membership "a query without side effects". Its amendment of
  2026-11-20 said the query carries the preloads, because of P2. The client and P1 do not
  follow the amendment: `c-xref-get-membership` sends none,
- `-about` sends the preloads since 7e1799601 (2026-11-20). Its answer does not read them.
  It sends them only so that P2 does not release the held files,
- every request also runs the scan and the removal. `-dump` is meant to show the table as
  it is (`answeredWithoutReferences()`), but the removal has run before it shows it,
- `answeredWithoutReferences()` already names most of the project requests, but only the
  goal asks it,

_we propose to_
- **divide the requests into project requests and code requests**, as in Terms,
- **make the project requests** `-openproject`, `-get-membership`, `-get` and `-about`.
  `-dump` reads references, but it takes the same way as a project request, so that it
  shows the table as it is,
- **let a project request carry no preload.** P1 and P2 then hold only for the code
  requests. P4 already says this for `-openproject`,
- **let a project request neither hold nor release a file.** The held set stays as the
  last code request left it,
- **let a project request reload a changed `.c-xrefrc`**, since the config is the
  project. It reads the project as it is now,
- **let a project request skip the rest of CHANGED, and SCAN, REMOVE, GOAL and BUILD.**
  The next code request finds the changes, since a change is a difference (ADR-0036) and
  waiting does not lose one,
- **let `-openproject` keep the scan.** Opening a project includes finding its files and
  includes. The membership's `visible` reads the include graph, and the client asks the
  membership right after the open, before any code request,
- **let one predicate in the server name the project requests**, and let `callServer()`
  ask it before CHANGED,

_to achieve_
- a project request that the client can send at any time, e.g. a membership check before
  each code request, without making the next code request do more,
- one place that says which requests take the short way,

_accepting that_
- the client must know the divide too, and send no preload with a project request.

## Decision Outcome

In order:

1. A test first: a held header, a project request, then a code request that sends the
   same header. The code request sees no change.
2. The predicate and the short way in `callServer()`, with the config reload, and the
   scan for `-openproject`.
3. The client sends no preload with `-about`. `c-xref-about-sends-the-modified-buffers`
   in `editors/emacs/tests/c-xref-preload-tests.el` turns into its opposite.
4. P1, P2 and the sentence after them in `doc/docs/14-protocol.adoc`.

`tests/test_a_header_let_go_before_an_exit_is_still_changed_after_a_restart` lets go of a
held header with a `-get-membership`, and builds nothing. After this, only a code request
can let go. The test then needs a code request on another file, one that does not build
the header's CU.

## Consequences and Risks

- A project request is safe to send at any time. It does not change what the next code
  request builds.
- A project request answers from the references as the last code request left them.
  `-dump` then shows the table as it is.
- `-get-membership` answers `own` from `isAnOwnFile()`, which reads the path, the config
  and the nested `.c-xrefrc` files on disk. It answers `visible` from the include graph,
  which the scan fills. The graph is as the last `-openproject` or code request left it.
  An include added since then shows up at the next code request.
- A project request that reloads the config must leave the config's seen token as it is.
  The removal sets it (`src/rebuild.c`), and a project request does not remove. The next
  code request then sees the config as changed, and scans and removes everything.
- A new operation has to be put in one of the two kinds. The predicate is the place to do
  that.
- With notifications for the held files (LSP's `didOpen`, `didChange` and `didClose`), no
  request restates the held set, and P1 and P2 go. The divide stays: a code request still
  needs the code to be current, and a project request does not. An ADR for those
  notifications is not written yet.

## Considered Options

- Project requests carry no preload and skip the shape (this ADR)
- Every request carries the preloads, as the ADR-0030 amendment said
- Notifications now: the editor says when a buffer is held, changed or let go
- Divide by command and query instead of by what the answer reads

### Every request carries the preloads

The client sends the preloads with every project request too. P1 and P2 stay as they
are. The held set is then right after a project request, but the request still runs the
scan and the removal, and the client writes a tmp file for each modified buffer. A
membership check before each code request then costs as much as a small code request.

### Notifications now

The editor says `didOpen`, `didChange` and `didClose`, and no request restates the held
set. The native protocol then comes close to LSP. This is the larger change. It changes
the client and the server, and every protocol test. The divide is needed with it too, so
this ADR is a step on the way.

### Command and query

A query asks and changes nothing, and a command changes something. But a Push is a query
in this sense, and it must refresh the code first. A Rename only answers with edits. So
command and query do not say which requests can take the short way. What the answer reads
does.
