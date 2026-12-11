;;; c-xref-replacement-tests.el --- tests of a refactoring's replacements  -*- lexical-binding: t; -*-

(require 'ert)

(defun c-xref-test-replacement (old new)
  "The server's replacement of OLD with NEW at point."
  (format "<replacement>\n <str len=%d>%s</str>  <str len=%d>%s</str>\n</replacement>\n"
          (length old) old (length new) new))

(ert-deftest c-xref-a-replacement-realigns-the-lines-continuing-its-line ()
  (let ((answer (c-xref-test-replacement "newFunction_" "addDeclaringFilesOf")))
    (delete-other-windows)
    (switch-to-buffer (get-buffer-create "source.c"))
    (erase-buffer)
    (c-mode)
    (setq indent-tabs-mode nil)
    (insert "static int newFunction_(ReferenceableItem *items[], int fileNumbers[],\n"
            "                        int fileCount, int i) {\n"
            "    return 0;\n"
            "}\n")
    (goto-char (point-min))
    (search-forward "newFunction_")
    (goto-char (match-beginning 0))
    (c-xref-server-dispatch answer 0 (length answer)
                            (list (cons 'caller-window (selected-window))))
    (should (equal (buffer-substring (point-min) (progn (goto-char (point-min)) (forward-line 2) (point)))
                   (concat "static int addDeclaringFilesOf(ReferenceableItem *items[], int fileNumbers[],\n"
                           "                               int fileCount, int i) {\n")))))

(ert-deftest c-xref-a-replacement-in-a-body-leaves-the-rest-of-the-body-alone ()
  (let ((answer (c-xref-test-replacement "counter" "total")))
    (delete-other-windows)
    (switch-to-buffer (get-buffer-create "source.c"))
    (erase-buffer)
    (c-mode)
    (setq indent-tabs-mode nil)
    (insert "int f(void) {\n"
            "    int counter = 0;\n"
            "        return counter;\n"
            "}\n")
    (goto-char (point-min))
    (search-forward "counter")
    (goto-char (match-beginning 0))
    (c-xref-server-dispatch answer 0 (length answer)
                            (list (cons 'caller-window (selected-window))))
    (should (equal (buffer-string)
                   (concat "int f(void) {\n"
                           "    int total = 0;\n"
                           "        return counter;\n"
                           "}\n")))))

(defun c-xref-test-goto (file offset)
  "The server's goto to OFFSET, counted from 0, in FILE."
  (format "<goto>\n <position-off off=%d len=%d>%s</position-off>\n</goto>\n"
          offset (length file) file))

;; The server computes the offsets of a series of replacements beforehand, counting
;; the lengths its earlier replacements change. A re-indent after the first one also
;; moves the text that the second offset points at, e.g. the call after the definition
;; of an extracted function, when it is renamed.
(ert-deftest c-xref-a-series-of-replacements-finds-each-after-a-realignment ()
  (let* ((directory (make-temp-file "c-xref-replacements" t))
         (file (expand-file-name "source.c" directory))
         (c-xref-run-find-file-hooks nil)
         (old "newFunction_")
         (new "setKnowledgeNoticeAndSeen")
         (first-offset) (second-offset) (answer))
    (unwind-protect
        (progn
          (with-temp-file file
            (insert "static void newFunction_(FileItem *fileItem,\n"
                    "                         FileTimestamp knowledgeTime) {\n"
                    "}\n"
                    "\n"
                    "void f(void) {\n"
                    "    newFunction_(item, time);\n"
                    "}\n"))
          (delete-other-windows)
          (c-xref-find-file file)
          (c-mode)
          (setq indent-tabs-mode nil)
          (goto-char (point-min))
          (search-forward old)
          (setq first-offset (1- (match-beginning 0)))
          (search-forward old)
          (setq second-offset (+ (1- (match-beginning 0)) (- (length new) (length old))))
          (setq answer (concat (c-xref-test-goto file first-offset)
                               (c-xref-test-replacement old new)
                               (c-xref-test-goto file second-offset)
                               (c-xref-test-replacement old new)))
          (c-xref-server-dispatch answer 0 (length answer)
                                  (list (cons 'caller-window (selected-window))))
          (should (equal (buffer-string)
                         (concat "static void setKnowledgeNoticeAndSeen(FileItem *fileItem,\n"
                                 "                                      FileTimestamp knowledgeTime) {\n"
                                 "}\n"
                                 "\n"
                                 "void f(void) {\n"
                                 "    setKnowledgeNoticeAndSeen(item, time);\n"
                                 "}\n"))))
      (when (get-file-buffer file)
        (with-current-buffer (get-file-buffer file) (set-buffer-modified-p nil))
        (kill-buffer (get-file-buffer file)))
      (delete-directory directory t))))
