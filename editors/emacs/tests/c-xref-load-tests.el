;;; c-xref-load-tests.el --- tests of loading a clone with load.el  -*- lexical-binding: t; -*-

;; load.el builds the server only when the clone has none. After a pull the
;; upgrade rebuilds it, so Emacs does not start with a compilation.

(require 'ert)
(require 'cl-lib)

(defun c-xref-test-load-clone (with-server)
  "Load a copy of load.el in a fake clone. Return the commands it compiled.
WITH-SERVER says if the clone has a built src/c-xref."
  (let ((clone (make-temp-file "c-xref-clone" t))
        (compiled nil)
        (c-xref-exec-directory c-xref-exec-directory))
    (unwind-protect
        (progn
          (copy-file (expand-file-name "load.el" c-xref-install-directory)
                     (file-name-as-directory clone))
          (make-directory (expand-file-name "editors/emacs" clone) t)
          (write-region "" nil (expand-file-name "editors/emacs/c-xrefactory.el" clone))
          (make-directory (expand-file-name "src" clone))
          (when with-server
            (write-region "" nil (expand-file-name "src/c-xref" clone)))
          (cl-letf (((symbol-function 'compile)
                     (lambda (command &rest _) (push command compiled))))
            (load (expand-file-name "load.el" clone) nil t))
          compiled)
      (delete-directory clone t))))

(ert-deftest c-xref-load-builds-a-clone-without-a-server ()
  (should (equal (c-xref-test-load-clone nil) '("make"))))

(ert-deftest c-xref-load-does-not-build-a-clone-with-a-server ()
  (should (null (c-xref-test-load-clone t))))
