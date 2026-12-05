;;; check-elisp.el --- byte-compile the elisp as a check  -*- lexical-binding: t; -*-
;; Byte-compile the elisp as a check, with compileCxrefactory.el, the same script
;; that `make compile' runs when installing.
;;
;; Here we only want to know that everything still compiles, so the .elc files
;; are written to a temporary directory and thrown away. A warning fails the
;; check, since it is what the user sees in *Warnings*.

(require 'bytecomp)  ; so byte-compile-dest-file-function is special before we bind it

(let* ((tmp (make-temp-file "cxref-elc" t))
       (byte-compile-dest-file-function
        (lambda (file)
          (expand-file-name (concat (file-name-nondirectory file) "c") tmp)))
       (byte-compile-error-on-warn t)
       ;; A .elc left by an earlier install must not hide a newer source
       (load-prefer-newer t))
  (add-hook 'kill-emacs-hook (lambda () (delete-directory tmp t)))
  (load (expand-file-name "compileCxrefactory.el") nil t)
  (let ((missing (seq-remove (lambda (file)
                               (file-exists-p (expand-file-name (concat file "c") tmp)))
                             compile-cxrefactory-files)))
    (when missing
      (message "Not compiled: %s" (string-join missing ", ")))
    (kill-emacs (if missing 1 0))))
