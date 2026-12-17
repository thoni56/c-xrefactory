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
            (should (equal (buffer-string)
                           "  // The project root is scanned. Add -I, -D and more directories here.\n"))))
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

;; Given no current project and a file in a directory which has no
;; dominating .c-xrefrc
;; When the user performs an operation on that file
;; Then creation of a project is offered
;; And the operation is retried
(ert-deftest c-xref-a-file-without-a-project-is-offered-one-and-the-request-goes-on ()
  (let ((root (make-temp-file "c-xref-project" t))
        (c-xref-active-project nil))
    (make-directory (expand-file-name "sub" root))
    (unwind-protect
        (cl-letf (((symbol-function 'y-or-n-p) (lambda (&rest _) t))
                  ((symbol-function 'yes-or-no-p) (lambda (&rest _) t))
                  ((symbol-function 'c-xref-yes-or-no-window) (lambda (&rest _) t))
                  ((symbol-function 'c-xref-find-project-root) (lambda (&rest _) root))
                  ((symbol-function 'read-directory-name) (lambda (_prompt dir &rest _) dir)))
          (should (equal (c-xref-test-sent-by-requests root (list #'ignore))
                         (list (format "-openproject \"%s\"" root)
                               (format "-get-membership \"%s\"" (expand-file-name "sub/source.c" root)))))
          (should (file-exists-p (expand-file-name ".c-xrefrc" root))))
      (delete-directory root t))))

;; Given no current project and a file in a directory which has no
;; dominating .c-xrefrc
;; When the user performs an operation on that file
;; And declines the offer of a project
;; Then the operation stops
(ert-deftest c-xref-a-file-without-a-project-stops-the-request-when-the-offer-is-declined ()
  (let ((root (make-temp-file "c-xref-project" t))
        (c-xref-active-project nil))
    (make-directory (expand-file-name "sub" root))
    (unwind-protect
        (cl-letf (((symbol-function 'c-xref-yes-or-no-window) (lambda (&rest _) nil))
                  ((symbol-function 'c-xref-find-project-root) (lambda (&rest _) root))
                  ((symbol-function 'read-directory-name) (lambda (_prompt dir &rest _) dir)))
          (should-error (c-xref-test-sent-by-requests root (list #'ignore)) :type 'user-error)
          (should-not (file-exists-p (expand-file-name ".c-xrefrc" root))))
      (delete-directory root t))))

;; Given no current project and a file in a directory which has no
;; dominating .c-xrefrc
;; When the user performs an operation on that file
;; And accepts the offer of a project, with a root that is not above the file
;; Then the root is refused and the operation stops
(ert-deftest c-xref-a-project-offered-for-a-file-must-have-its-root-above-the-file ()
  (let ((root (make-temp-file "c-xref-project" t))
        (c-xref-active-project nil))
    (make-directory (expand-file-name "sub" root))
    (make-directory (expand-file-name "other" root))
    (unwind-protect
        (cl-letf (((symbol-function 'c-xref-yes-or-no-window) (lambda (&rest _) t))
                  ((symbol-function 'c-xref-find-project-root) (lambda (&rest _) root))
                  ((symbol-function 'read-directory-name)
                   (lambda (&rest _) (expand-file-name "other" root))))
          (should-error (c-xref-test-sent-by-requests root (list #'ignore)) :type 'user-error)
          (should-not (file-exists-p (expand-file-name "other/.c-xrefrc" root))))
      (delete-directory root t))))

;; A ~/.c-xrefrc is an old user-central config, and the server's search
;; stops at the home directory too
(ert-deftest c-xref-the-nearest-project-root-is-never-the-home-directory ()
  (let* ((home (make-temp-file "c-xref-home" t))
         (process-environment (cons (concat "HOME=" home) process-environment)))
    (make-directory (expand-file-name "repo/sub" home) t)
    (with-temp-file (expand-file-name ".c-xrefrc" home) (insert "[old]\n  .\n"))
    (unwind-protect
        (should-not (c-xref-nearest-project-root (expand-file-name "repo/sub/source.c" home)))
      (delete-directory home t))))

;; Given no current project and a buffer which visits no file, e.g. *magit*
;; When the user performs an operation there
;; Then the operation stops with a message naming the buffer
;; And nothing is sent to the server
(ert-deftest c-xref-a-request-from-a-buffer-without-a-file-stops ()
  (let ((sent nil)
        (c-xref-active-project nil)
        (c-xref-project-opened-on nil))
    (with-temp-buffer
      (cl-letf (((symbol-function 'c-xref-send-data-to-running-process)
                 (lambda (data _proc) (push data sent))))
        (let ((err (should-error (c-xref-entry-point-make-initialisations) :type 'user-error)))
          (should (string-match-p (regexp-quote (buffer-name)) (cadr err))))))
    (should-not sent)))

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

(ert-deftest c-xref-the-project-menu-has-switch ()
  (should (eq (lookup-key c-xref-project-menu [c-xref-prj-switch])
              'c-xref-project-switch-to-the-project-of-this-file))
  (should (string-prefix-p "Switch" (cadr (assq 'c-xref-prj-switch c-xref-project-menu)))))

(ert-deftest c-xref-switch-to-the-project-of-this-file-restarts-on-its-root ()
  (let* ((root (c-xref-test-make-config-root))
         (c-xref-active-project "/another/project")
         (restarted nil))
    (unwind-protect
        (with-temp-buffer
          (setq buffer-file-name (expand-file-name "sub/source.c" root))
          (cl-letf (((symbol-function 'c-xref-restart-on-project)
                     (lambda (chosen) (setq restarted chosen))))
            (c-xref-project-switch-to-the-project-of-this-file))
          (should (equal restarted root)))
      (delete-directory root t))))

(ert-deftest c-xref-switch-to-the-project-of-this-file-forgets-a-declined-switch ()
  (let* ((root (c-xref-test-make-config-root))
         (c-xref-active-project "/another/project")
         (c-xref-declined-project-roots (list "/a" root)))
    (unwind-protect
        (with-temp-buffer
          (setq buffer-file-name (expand-file-name "sub/source.c" root))
          (cl-letf (((symbol-function 'c-xref-restart-on-project) #'ignore))
            (c-xref-project-switch-to-the-project-of-this-file))
          (should (equal c-xref-declined-project-roots (list "/a"))))
      (delete-directory root t))))

(ert-deftest c-xref-switch-to-the-project-of-a-file-outside-any-project-is-refused ()
  (let ((elsewhere (make-temp-file "c-xref-elsewhere" t)))
    (unwind-protect
        (with-temp-buffer
          (setq buffer-file-name (expand-file-name "other.c" elsewhere))
          (cl-letf (((symbol-function 'c-xref-restart-on-project) (lambda (_root) (ert-fail "restarted"))))
            (should-error (c-xref-project-switch-to-the-project-of-this-file) :type 'user-error)))
      (delete-directory elsewhere t))))

(ert-deftest c-xref-a-request-does-not-repeat-the-open-project ()
  (let ((c-xref-active-project "/the/project")
        (sent nil))
    (cl-letf (((symbol-function 'c-xref-send-data-to-running-process)
               (lambda (data _proc) (setq sent data)))
              ((symbol-function 'c-xref-wait-until-task-sync) #'ignore)
              ((symbol-function 'c-xref-server-read-answer-file-and-dispatch) #'ignore))
      (with-temp-buffer
        (c-xref-send-data-to-process-and-dispatch "-browse-next"
                                                  (list (cons 'process 'c-xref-server-process)))))
    (should (equal sent "-browse-next"))))
