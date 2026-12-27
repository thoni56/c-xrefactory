;;; c-xref-undo-tests.el --- which buffers an undone refactoring restores  -*- lexical-binding: t; -*-

(require 'ert)

(defun c-xref-test-undo-a-rename-in (suffix)
  "The buffer text after an undone rename in a file with SUFFIX."
  (let* ((file (make-temp-file "c-xref-undo" nil suffix "int before(void);\n"))
         (buffer (find-file-noselect file))
         (c-xref-multifile-undo-state nil)
         (c-xref-detailed-refactoring-confirmations nil))
    (unwind-protect
        (cl-letf (((symbol-function 'c-xref-yes-or-no-window) (lambda (&rest _) t))
                  ((symbol-function 'c-xref-save-modified-files-with-question) #'ignore))
          (with-current-buffer buffer
            (c-xref-multifile-undo-set-buffer-switch-point "renaming")
            (goto-char (point-min))
            (search-forward "before")
            (replace-match "after"))
          (c-xref-undo-last-refactoring nil)
          (with-current-buffer buffer (buffer-string)))
      (with-current-buffer buffer (set-buffer-modified-p nil))
      (kill-buffer buffer)
      (delete-file file))))

(ert-deftest c-xref-undo-restores-a-c-file ()
  (should (equal (c-xref-test-undo-a-rename-in ".c") "int before(void);\n")))

;; The server says which files to edit, e.g. a .mock that a _tests.c includes
(ert-deftest c-xref-undo-restores-an-included-file-of-any-suffix ()
  (should (equal (c-xref-test-undo-a-rename-in ".mock") "int before(void);\n")))
