;;; c-xref-project-tests.el --- tests of the Project menu  -*- lexical-binding: t; -*-

(require 'ert)

;; An open writes the recent roots to their file, so not to the user's own
(setq c-xref-recent-projects-file (make-temp-file "c-xref-recent-projects"))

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

(defun c-xref-test-opens (sent)
  "The opens among SENT."
  (seq-filter (lambda (data) (string-prefix-p "-openproject" data)) sent))

(ert-deftest c-xref-the-first-request-opens-the-project-at-the-nearest-config ()
  (let ((root (c-xref-test-make-config-root))
        (c-xref-active-project nil))
    (unwind-protect
        (should (equal (c-xref-test-opens (c-xref-test-sent-by-requests root (list #'ignore)))
                       (list (format "-openproject \"%s\"" root))))
      (delete-directory root t))))

(ert-deftest c-xref-a-second-request-does-not-open-the-project-again ()
  (let ((root (c-xref-test-make-config-root))
        (c-xref-active-project nil))
    (unwind-protect
        (should (equal (c-xref-test-opens (c-xref-test-sent-by-requests root (list #'ignore #'ignore)))
                       (list (format "-openproject \"%s\"" root))))
      (delete-directory root t))))

(ert-deftest c-xref-a-request-after-the-server-died-opens-the-project-again ()
  (let ((root (c-xref-test-make-config-root))
        (c-xref-active-project nil))
    (unwind-protect
        (should (equal (c-xref-test-opens (c-xref-test-sent-by-requests
                        root (list #'ignore
                                   (lambda ()
                                     (let ((server (car c-xref-server-process)))
                                       (delete-process server)
                                       (while (process-live-p server)
                                         (accept-process-output server 0.05)))))))
                       (list (format "-openproject \"%s\"" root)
                             (format "-openproject \"%s\"" root))))
      (delete-directory root t))))

(ert-deftest c-xref-a-request-from-a-new-buffer-asks-for-its-membership ()
  (let ((root (c-xref-test-make-config-root))
        (c-xref-active-project nil))
    (unwind-protect
        (should (equal (c-xref-test-sent-by-requests root (list #'ignore))
                       (list (format "-openproject \"%s\"" root)
                             (format "-get-membership \"%s\"" (expand-file-name "sub/source.c" root)))))
      (delete-directory root t))))

(ert-deftest c-xref-the-membership-answer-is-kept-in-the-dispatch-data ()
  (let ((answer "<membership len=7>visible</membership>")
        (dispatch-data (list (cons 'caller-window (selected-window)))))
    (c-xref-server-dispatch answer 0 (length answer) dispatch-data)
    (should (equal (cdr (assoc 'membership dispatch-data)) "visible"))))

(ert-deftest c-xref-a-second-request-from-the-buffer-does-not-ask-again ()
  (let ((root (c-xref-test-make-config-root))
        (c-xref-active-project nil))
    (unwind-protect
        (should (equal (seq-filter (lambda (data) (string-prefix-p "-get-membership" data))
                                   (c-xref-test-sent-by-requests root (list #'ignore #'ignore)))
                       (list (format "-get-membership \"%s\"" (expand-file-name "sub/source.c" root)))))
      (delete-directory root t))))

;; A request from a buffer whose file the server says is MEMBERSHIP, with the
;; project at ROOT already open. The server is a cat and is never sent anything.

(defmacro c-xref-test-request-from (file membership &rest body)
  "Run BODY in a buffer visiting FILE, which the open project's server calls MEMBERSHIP."
  (declare (indent 2))
  `(let* ((server (start-process "c-xref-test-cat" nil "cat"))
          (c-xref-server-process (cons server (cons "" nil)))
          (c-xref-project-opened-on server))
     (unwind-protect
         (with-temp-buffer
           (setq buffer-file-name ,file)
           (cl-letf (((symbol-function 'c-xref-send-data-to-running-process)
                      (lambda (data _proc) (error "No server in this test, sent: %s" data)))
                     ((symbol-function 'c-xref-get-membership) (lambda (_file) ,membership)))
             ,@body))
       (delete-process server))))

(ert-deftest c-xref-a-request-from-an-outside-file-without-a-project-stops ()
  (let* ((root (c-xref-test-make-config-root))
         (elsewhere (make-temp-file "c-xref-elsewhere" t))
         (c-xref-active-project root))
    (unwind-protect
        (c-xref-test-request-from (expand-file-name "other.c" elsewhere) "outside"
          (should (equal (cadr (should-error (c-xref-entry-point-make-initialisations)
                                             :type 'user-error))
                         (format "%s is not part of the project %s"
                                 (abbreviate-file-name (expand-file-name "other.c" elsewhere))
                                 (abbreviate-file-name root)))))
      (delete-directory root t)
      (delete-directory elsewhere t))))

(ert-deftest c-xref-a-request-from-a-file-in-another-project-switches-on-yes ()
  (let* ((root (c-xref-test-make-config-root))
         (other (c-xref-test-make-config-root))
         (c-xref-active-project root)
         (asked nil)
         (done nil))
    (unwind-protect
        (c-xref-test-request-from (expand-file-name "sub/source.c" other)
            (if (member 'opened done) "own" "outside")
          (cl-letf (((symbol-function 'c-xref-yes-or-no-window)
                     (lambda (text &rest _) (setq asked text) t))
                    ((symbol-function 'c-xref-stop-server)
                     (lambda () (push 'stopped done)))
                    ((symbol-function 'c-xref-open-project)
                     (lambda (opened-root) (push 'opened done) (push opened-root done) opened-root)))
            (c-xref-entry-point-make-initialisations))
          (should (string-match-p (regexp-quote (abbreviate-file-name other)) asked))
          (should (equal (reverse done) (list 'stopped 'opened other))))
      (delete-directory root t)
      (delete-directory other t))))

(ert-deftest c-xref-a-file-still-outside-after-the-switch-stops-the-request ()
  (let* ((root (c-xref-test-make-config-root))
         (other (c-xref-test-make-config-root))
         (c-xref-active-project root))
    (unwind-protect
        (c-xref-test-request-from (expand-file-name "sub/source.c" other) "outside"
          (cl-letf (((symbol-function 'c-xref-yes-or-no-window) (lambda (&rest _) t))
                    ((symbol-function 'c-xref-stop-server) #'ignore)
                    ((symbol-function 'c-xref-open-project) #'identity))
            (should (equal (cadr (should-error (c-xref-entry-point-make-initialisations)
                                               :type 'user-error))
                           (format "%s is not part of the project %s"
                                   (abbreviate-file-name (expand-file-name "sub/source.c" other))
                                   (abbreviate-file-name other))))))
      (delete-directory root t)
      (delete-directory other t))))

(ert-deftest c-xref-a-no-to-the-switch-is-remembered-for-that-project ()
  (let* ((root (c-xref-test-make-config-root))
         (other (c-xref-test-make-config-root))
         (c-xref-active-project root)
         (c-xref-declined-project-roots nil)
         (asked 0))
    (unwind-protect
        (c-xref-test-request-from (expand-file-name "sub/source.c" other) "outside"
          (cl-letf (((symbol-function 'c-xref-yes-or-no-window)
                     (lambda (&rest _) (setq asked (1+ asked)) nil)))
            (should-error (c-xref-entry-point-make-initialisations) :type 'user-error)
            (should-error (c-xref-entry-point-make-initialisations) :type 'user-error))
          (should (equal asked 1)))
      (delete-directory root t)
      (delete-directory other t))))

(ert-deftest c-xref-project-switch-opens-the-chosen-root-on-a-new-server ()
  (let ((root (c-xref-test-make-config-root))
        (done nil))
    (unwind-protect
        (cl-letf (((symbol-function 'read-directory-name) (lambda (&rest _) root))
                  ((symbol-function 'c-xref-stop-server) (lambda () (push 'stopped done)))
                  ((symbol-function 'c-xref-open-project)
                   (lambda (opened-root) (push (list 'opened opened-root) done) opened-root)))
          (call-interactively #'c-xref-project-switch)
          (should (equal (reverse done) (list 'stopped (list 'opened root)))))
      (delete-directory root t))))

(ert-deftest c-xref-an-opened-root-comes-first-among-the-recent-roots ()
  (let ((c-xref-recent-project-roots (list "/b" "/a"))
        (c-xref-server-process nil))
    (cl-letf (((symbol-function 'c-xref-send-data-to-running-process) #'ignore)
              ((symbol-function 'c-xref-wait-until-task-sync) #'ignore)
              ((symbol-function 'c-xref-server-read-answer-file-and-dispatch) #'ignore))
      (c-xref-open-project "/a"))
    (should (equal c-xref-recent-project-roots (list "/a" "/b")))))

(ert-deftest c-xref-an-open-writes-the-recent-roots-to-their-file ()
  (let ((c-xref-recent-projects-file (make-temp-file "c-xref-recent"))
        (c-xref-recent-project-roots (list "/b"))
        (c-xref-server-process nil))
    (unwind-protect
        (progn
          (cl-letf (((symbol-function 'c-xref-send-data-to-running-process) #'ignore)
                    ((symbol-function 'c-xref-wait-until-task-sync) #'ignore)
                    ((symbol-function 'c-xref-server-read-answer-file-and-dispatch) #'ignore))
            (c-xref-open-project "/a"))
          (setq c-xref-recent-project-roots nil)
          (c-xref-read-recent-project-roots)
          (should (equal c-xref-recent-project-roots (list "/a" "/b"))))
      (delete-file c-xref-recent-projects-file))))

(ert-deftest c-xref-no-file-of-recent-roots-means-none ()
  (let ((c-xref-recent-projects-file "/nonexistent/c-xref-recent-projects")
        (c-xref-recent-project-roots (list "/a")))
    (c-xref-read-recent-project-roots)
    (should-not c-xref-recent-project-roots)))

(ert-deftest c-xref-project-switch-refuses-a-directory-without-a-config ()
  (let ((directory (make-temp-file "c-xref-not-a-project" t))
        (stopped nil))
    (unwind-protect
        (cl-letf (((symbol-function 'read-directory-name) (lambda (&rest _) directory))
                  ((symbol-function 'c-xref-stop-server) (lambda () (setq stopped t)))
                  ((symbol-function 'c-xref-open-project) (lambda (_root) (ert-fail "opened"))))
          (should-error (call-interactively #'c-xref-project-switch) :type 'user-error)
          (should-not stopped))
      (delete-directory directory t))))

(ert-deftest c-xref-the-project-menu-has-switch ()
  (should (eq (lookup-key c-xref-project-menu [c-xref-prj-switch]) 'c-xref-project-switch))
  (should (string-prefix-p "Switch" (cadr (assq 'c-xref-prj-switch c-xref-project-menu)))))

(ert-deftest c-xref-the-project-menu-has-switch-to-recent ()
  (should (eq (plist-get (nthcdr 4 (assq 'c-xref-prj-recent c-xref-project-menu)) :filter)
              'c-xref-recent-projects-menu)))

(ert-deftest c-xref-project-switch-starts-from-the-project-above-the-file ()
  (let ((root (c-xref-test-make-config-root))
        (offered nil))
    (unwind-protect
        (with-temp-buffer
          (setq buffer-file-name (expand-file-name "sub/source.c" root))
          (cl-letf (((symbol-function 'read-directory-name)
                     (lambda (_prompt dir &rest _) (setq offered dir) root)))
            (c-xref-read-project-root))
          (should (equal offered (file-name-as-directory root))))
      (delete-directory root t))))

(ert-deftest c-xref-project-switch-offers-the-recent-roots-as-defaults ()
  (let ((c-xref-recent-project-roots (list "/b" "/a"))
        (defaults nil))
    (with-temp-buffer
      (cl-letf (((symbol-function 'read-directory-name)
                 (lambda (_prompt _dir default &rest _) (setq defaults default) "/b")))
        (c-xref-read-project-root)))
    (should (equal defaults (list "/b" "/a")))))

(ert-deftest c-xref-switch-to-recent-lists-the-recent-projects-that-are-still-there ()
  (let* ((roots (cl-loop repeat 12 collect (c-xref-test-make-config-root)))
         (gone (make-temp-file "c-xref-gone" t))
         (c-xref-recent-project-roots (cons gone roots)))
    (unwind-protect
        (should (equal (mapcar #'cadr (cdr (c-xref-recent-projects-menu nil)))
                       (mapcar (lambda (root)
                                 (format "%s (%s)" (file-name-nondirectory root)
                                         (abbreviate-file-name root)))
                               (seq-take roots 10))))
      (dolist (root roots) (delete-directory root t))
      (delete-directory gone t))))

(ert-deftest c-xref-switch-to-recent-switches-to-the-chosen-project ()
  (let* ((root (c-xref-test-make-config-root))
         (c-xref-recent-project-roots (list root))
         (switched nil))
    (unwind-protect
        (cl-letf (((symbol-function 'c-xref-project-switch)
                   (lambda (chosen) (setq switched chosen))))
          (call-interactively (cddr (cadr (c-xref-recent-projects-menu nil))))
          (should (equal switched root)))
      (delete-directory root t))))
