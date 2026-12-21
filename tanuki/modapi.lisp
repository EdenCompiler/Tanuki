;;;; modapi.lisp — compatibility entrypoint.
;;;; The former monolith is split into modding/helpers.lisp, packages.lisp, and loader.lisp.
;;;; TANUKI-API remains the same public umbrella; module packages re-export
;;;; the same symbol identities. Existing source mods require no changes.
(in-package :tanuki)
