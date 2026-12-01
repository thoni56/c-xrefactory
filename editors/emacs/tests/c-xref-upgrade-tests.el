;;; c-xref-upgrade-tests.el --- tests of upgrading the installation  -*- lexical-binding: t; -*-

;; After an upgrade the echo area says which version was installed. That is
;; the revision the build wrote into src/options_config.h, the same one the
;; server's About reports.

(require 'ert)

(ert-deftest c-xref-installed-version-is-the-built-revision ()
  (let ((c-xref-install-directory (make-temp-file "c-xref-install" t)))
    (unwind-protect
        (progn
          (make-directory (expand-file-name "src" c-xref-install-directory))
          (with-temp-file (expand-file-name "src/options_config.h" c-xref-install-directory)
            (insert "#define GIT_HASH \"1.10.0-3-g46498\"\n#define VERSION \"1.10.0\"\n"))
          (should (equal (c-xref-installed-version) "1.10.0-3-g46498")))
      (delete-directory c-xref-install-directory t))))

;; An upgrade reloads the new code into a running Emacs. A refactoring that
;; the new server offers must then have its name in the menu.

(ert-deftest c-xref-reload-replaces-the-refactorings ()
  (let ((before c-xref-refactorings-assoc-list))
    (unwind-protect
        (progn
          (setq c-xref-refactorings-assoc-list
                (list (list c-xref_PPC_AVR_RENAME_SYMBOL "Rename Symbol" 'c-xref-rename-symbol nil)))
          (load (expand-file-name "c-xref.el" c-xref-elisp-directory) nil t)
          (should (equal (cadr (assoc c-xref_PPC_AVR_INLINE_VARIABLE c-xref-refactorings-assoc-list))
                         "Inline Variable")))
      (setq c-xref-refactorings-assoc-list before))))

;; A menu entry that an upgrade renames or removes must go from the menu.

(ert-deftest c-xref-reload-replaces-the-menus ()
  (define-key c-xref-search-menu [c-xref-stale] '("Stale" . ignore))
  (load (expand-file-name "c-xrefactory.el" c-xref-elisp-directory) nil t)
  (should-not (lookup-key c-xref-search-menu [c-xref-stale])))
