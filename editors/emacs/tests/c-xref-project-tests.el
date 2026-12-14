;;; c-xref-project-tests.el --- tests of the Project menu  -*- lexical-binding: t; -*-

(require 'ert)

(ert-deftest c-xref-project-new-in-a-buffer-without-a-file-starts-from-its-directory ()
  (let ((directory (file-name-as-directory (make-temp-file "c-xref-project" t)))
        (offered nil))
    (unwind-protect
        (with-temp-buffer
          (setq default-directory directory)
          (cl-letf (((symbol-function 'read-directory-name)
                     (lambda (_prompt dir &rest _) (setq offered dir) dir)))
            (c-xref-project-new))
          (should (equal offered directory)))
      (delete-directory directory t))))

(ert-deftest c-xref-project-show-active-shows-the-root-path-short ()
  (let ((c-xref-active-project (expand-file-name "~/project"))
        (shown nil))
    (cl-letf (((symbol-function 'c-xref-entry-point-make-initialisations) #'ignore)
              ((symbol-function 'message)
               (lambda (format &rest arguments) (setq shown (apply #'format format arguments)))))
      (c-xref-project-active))
    (should (equal shown "Active project: ~/project"))))

(ert-deftest c-xref-project-mismatch-shows-the-locked-root-path-short ()
  (let ((asked nil))
    (cl-letf (((symbol-function 'c-xref-server-dispatch-read-record)
               (lambda (_ss i _len _tag) (cons (expand-file-name "~/project") i)))
              ((symbol-function 'c-xref-yes-or-no-window)
               (lambda (text &rest _) (setq asked text) nil)))
      (should-error (c-xref-server-dispatch-project-mismatch nil 0 0 nil)))
    (should (string-match-p "locked to project '~/project'" asked))))

(ert-deftest c-xref-project-new-asks-only-for-the-root ()
  (let* ((directory (file-name-as-directory (make-temp-file "c-xref-project" t))))
    (unwind-protect
        (with-temp-buffer
          (setq default-directory directory)
          (cl-letf (((symbol-function 'read-directory-name)
                     (lambda (_prompt dir &rest _) dir))
                    ((symbol-function 'read-string)
                     (lambda (&rest _) (ert-fail "Project > New must not ask for a name"))))
            (c-xref-project-new))
          (with-temp-buffer
            (insert-file-contents (expand-file-name ".c-xrefrc" directory))
            (should (equal (buffer-string) "  .\n"))))
      (delete-directory directory t))))

(ert-deftest c-xref-project-new-says-where-the-project-is ()
  (let ((directory (file-name-as-directory (make-temp-file "c-xref-project" t)))
        (said nil))
    (unwind-protect
        (with-temp-buffer
          (setq default-directory directory)
          (cl-letf (((symbol-function 'read-directory-name)
                     (lambda (_prompt dir &rest _) dir))
                    ((symbol-function 'message)
                     (lambda (format &rest arguments) (setq said (apply #'format format arguments)))))
            (c-xref-project-new))
          (should (equal said (format "Created project at %s"
                                      (abbreviate-file-name (directory-file-name directory))))))
      (delete-directory directory t))))

;; A project root in a temporary directory, with the file a request is made
;; from in a directory below it. The server is a cat, and what the client
;; sends to it is collected instead.

(defun c-xref-test-make-config-root ()
  "A temporary project root with a .c-xrefrc, and return the root."
  (let ((root (make-temp-file "c-xref-project" t)))
    (make-directory (expand-file-name "sub" root))
    (with-temp-file (expand-file-name ".c-xrefrc" root) (insert "  .\n"))
    root))

(defun c-xref-test-sent-by-requests (root requests)
  "What REQUESTS requests from a file under ROOT send, oldest first.
REQUESTS is a list of functions, each called before the next request."
  (let ((sent nil)
        (c-xref-project-opened-on nil)
        (c-xref-server-process (cons (start-process "c-xref-test-cat" nil "cat") (cons "" nil))))
    (unwind-protect
        (with-temp-buffer
          ;; A real buffer with a file name: cl-letf on the buffer-file-name
          ;; primitive needs a native-comp trampoline a batch run cannot build.
          (setq buffer-file-name (expand-file-name "sub/source.c" root))
          (cl-letf (((symbol-function 'c-xref-send-data-to-running-process)
                     (lambda (data _proc) (push data sent)))
                    ((symbol-function 'c-xref-wait-until-task-sync) #'ignore)
                    ((symbol-function 'c-xref-server-read-answer-file-and-dispatch) #'ignore))
            (dolist (before-request requests)
              (funcall before-request)
              (c-xref-entry-point-make-initialisations))))
      (delete-process (car c-xref-server-process)))
    (reverse sent)))

(ert-deftest c-xref-the-first-request-opens-the-project-at-the-nearest-config ()
  (let ((root (c-xref-test-make-config-root))
        (c-xref-active-project nil))
    (unwind-protect
        (should (equal (c-xref-test-sent-by-requests root (list #'ignore))
                       (list (format "-openproject \"%s\"" root))))
      (delete-directory root t))))

(ert-deftest c-xref-a-second-request-does-not-open-the-project-again ()
  (let ((root (c-xref-test-make-config-root))
        (c-xref-active-project nil))
    (unwind-protect
        (should (equal (c-xref-test-sent-by-requests root (list #'ignore #'ignore))
                       (list (format "-openproject \"%s\"" root))))
      (delete-directory root t))))

(ert-deftest c-xref-a-request-after-the-server-died-opens-the-project-again ()
  (let ((root (c-xref-test-make-config-root))
        (c-xref-active-project nil))
    (unwind-protect
        (should (equal (c-xref-test-sent-by-requests
                        root (list #'ignore
                                   (lambda ()
                                     (let ((server (car c-xref-server-process)))
                                       (delete-process server)
                                       (while (process-live-p server)
                                         (accept-process-output server 0.05))))))
                       (list (format "-openproject \"%s\"" root)
                             (format "-openproject \"%s\"" root))))
      (delete-directory root t))))
