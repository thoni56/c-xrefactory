;;; compileCxrefactory.el --- byte-compile the elisp  -*- lexical-binding: t; -*-
;; Run by `make compile' when installing, and by check-elisp.el as a check.
;;
;; Each file is compiled on its own, as native compilation does in a user's Emacs,
;; so a file must declare what it uses from the others. They find each other
;; through this directory on the load-path. If a file does not compile, Emacs
;; exits with an error, so that make fails.

(defconst compile-cxrefactory-files
  '("c-xrefprotocol.el" "c-xrefdoc.el" "c-xrefactory.el" "c-xref.el"))

(let ((load-path (cons default-directory load-path))
      (ok t))
  (dolist (file compile-cxrefactory-files)
    (unless (byte-compile-file file)
      (setq ok nil)))
  (unless ok
    (kill-emacs 1)))
