;;; check-elisp.el --- byte-compile the elisp as a check  -*- lexical-binding: t; -*-
;; Byte-compile the elisp as a check.
;;
;; The compiled files are the point of `make compile' (used when installing),
;; not of this check: here we only want to know that everything still compiles,
;; so the .elc files are written to a temporary directory and thrown away.
;;
;; Each file is compiled on its own, as native compilation does in a user's Emacs,
;; so a file must declare what it uses from the others. A warning fails the check,
;; since it is what the user sees in *Warnings*.

(require 'bytecomp)  ; so byte-compile-dest-file-function is special before we bind it

(let* ((tmp (make-temp-file "cxref-elc" t))
       (byte-compile-dest-file-function
        (lambda (file)
          (expand-file-name (concat (file-name-nondirectory file) "c") tmp)))
       (byte-compile-error-on-warn t)
       (load-path (cons default-directory load-path))
       (ok t))
  (dolist (file '("c-xrefprotocol.el" "c-xrefdoc.el" "c-xrefactory.el" "c-xref.el"))
    (unless (byte-compile-file file)
      (setq ok nil)))
  (delete-directory tmp t)
  (kill-emacs (if ok 0 1)))
