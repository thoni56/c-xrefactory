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
