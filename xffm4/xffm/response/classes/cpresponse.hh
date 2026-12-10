#ifndef CPRESPONSE_HH
#define CPRESPONSE_HH

namespace xf {

class cpResponse: public pathResponse {
   using clipboard_t = ClipBoard<LocalDir>;
   const char *title_;
   const char *iconName_;
public:
    const char *title(void){ return _("Path");}
    const char *iconName(void){ return "dialog-question";}
    const char *label(void){ return _("Duplicate");}

    static void setDefaults(GtkWindow *dialog, GtkLabel *label){
      auto entry = GTK_ENTRY( g_object_get_data(G_OBJECT(dialog),"entry"));
      auto path = (const char *)g_object_get_data(G_OBJECT(entry), "path");
      auto base = g_path_get_basename(path);
      auto buffer = gtk_entry_get_buffer(entry);
      auto string = g_strconcat("<span color=\"green\"><b>",_("Duplicate"), "</b></span>", NULL);
      gtk_entry_buffer_set_text(buffer, base, -1);
      gtk_label_set_markup(label, string);
      g_free(base);
      g_free(string);
    }
    
    
    static void *asyncYes(void *data){
       asyncYesArg(data, "cp");      
       return NULL;
    }
};

class cpDropResponse {
   using clipboard_t = ClipBoard<LocalDir>;
   const char *title_;
   const char *iconName_;
   int copy_ = 1;
   bool active_ = true;

  public:
    const char *title(void){ return _("Copy files");}
    const char *iconName(void){ return "copy";}
    const char *label(void){ return "";}    
    int copy(void){ return copy_;}
    void copy(int value){ copy_ = value;}
    bool active(void){return active_;}
    void active(bool value){active_ = value;}

    static void *asyncYes(void *data){
      auto dialogObject = (DialogBasic<cpDropResponse> *)data;
       TRACE("asyncYes::  complete\n");
        dialogObject->lockResponse();
        dialogObject->subClass()->active(false);
        dialogObject->unlockResponse();
       return NULL;
    }
    static void *asyncNo(void *data){
      TRACE("asyncNo::  cancelled\n");
      auto dialogObject = (DialogBasic<cpDropResponse> *)data;
      dialogObject->lockResponse();
      dialogObject->subClass()->active(false);
      dialogObject->unlockResponse();
      //pthread_cond_wait(dialogObject->cond_p(), dialogObject->condMutex_p());
      //dialogObject->unlockCondition();
      return NULL;
    }

    static void performPasteAsync(const char *target){
      auto c =(clipboard_t *)g_object_get_data(G_OBJECT(Child::mainWidget()), "ClipBoard");
      auto text = c->clipBoardCache();
      gchar **files = g_strsplit(text, "\n", -1);
      if (!files) {
        ERROR_("*** Error: no files in clipboard\n");
        return;
      }
      
      int mode = 1; // copy
      if (strcmp(files[0], "copy")==0) mode = 1; 
      else if (strcmp(files[0], "move")==0) mode = 0;
      else if (strcmp(files[0], "link")==0) mode = -1;

      auto list = clipboard_t::removeUriFormat(files);
      g_strfreev(files);

      auto dialogObject = new DialogDrop<cpDropResponse>;
      auto dialog = dialogObject->dialog();
      dialogObject->setParent(GTK_WINDOW(Child::mainWidget()));
      dialogObject->setCloseBox("delete", _("Cancel"));
      dialogObject->subClass()->copy(mode);
     
      dialogObject->run(); // running in a thread...
                           // This is a progress dialog 
                           // which allows cancelation.
                           // Shows only on long operations.
      

      void **arg = (void **)calloc(4, sizeof (void *));
      arg[0] = (void *)dialogObject;
      arg[1] = (void *)list;
      arg[2] = (void *)g_strdup(target);
      TRACE("cpresponse.hh: list=%p\ntarget=%s\n", list, target);
      new Thread("performPasteAsync()", thread1, (void *)arg);
      // clipboard contents no longer needed
      c->clearClipBoard();

      TRACE("thread 1 detached\n");
     }
private:
  static void *thread1(void *data){
    TRACE("cpresponse.hh: thread1\n");

    void **arg = (void **)data;
    auto list = (GList *)arg[1];
    auto path = (char *)arg[2];
    auto src = (const char *)list->data;
    auto srcbase = g_path_get_basename(src);
    if (g_list_length(list) > 1) src = _("Multiple selections");
    auto tgt = g_path_get_basename(path);
    auto srcTgt = g_strconcat(srcbase, " ---> ", tgt, G_DIR_SEPARATOR_S, NULL);
    g_free(tgt);
    g_free(srcbase);

    auto dialogObject = (DialogDrop<cpDropResponse> *)arg[0];
    char *backup = NULL;
    for (auto l=list; l && l->data; l=l->next){
      TRACE("list: %s\n", (char *)l->data);
      auto base = g_path_get_basename((char *)l->data);
      auto tgtpath = g_strconcat(path, G_DIR_SEPARATOR_S, base, NULL);
      
      if (g_file_test(tgtpath, G_FILE_TEST_EXISTS)){
        auto tgtbase = g_path_get_basename(path);
        auto backupFile = g_strconcat(tgtbase, G_DIR_SEPARATOR_S, base, "~", NULL);

        char buffer[256];
        snprintf(buffer, 256, _(" (backup: %s)"), backupFile);
        if (backup == NULL) backup = g_strdup("");
        Basic::concat(&backup, buffer);
        Basic::concat(&backup, "\n");
        g_free(backupFile);
        g_free(tgtbase);
      }   
      g_free(base);
      g_free(tgtpath);
    }

    thread2(data);
    
    TRACE("thread2 unlockCondition.\n");
    // copy move async is done.
    const char *mode ="";
    switch (dialogObject->subClass()->copy()){
      case 1:
        mode = _("copy"); break;
      case 0:
        mode = _("move"); break;
      case -1:
        mode = _("link"); break;
    }

    //Print::showText(Child::getOutput(NULL));
    Print::printInfo(Child::getOutput(NULL), g_strdup_printf(" %s (%s) %s\n",  _("Operation completed"), mode, srcTgt)); 
    if (backup){
        Print::showText(Child::getOutput(NULL));     
        Print::printWarning(Child::getOutput(NULL), backup);  
    }
    g_free(srcTgt);

      dialogObject->lockResponse();
      bool active = dialogObject->subClass()->active();
      if (active){
        dialogObject->subClass()->active(false);
        // close dialog
        g_object_set_data(G_OBJECT(dialogObject->dialog()), "response", GINT_TO_POINTER(-1));
      }
      dialogObject->unlockResponse();

    return NULL;
  }
  
  static void *thread2(void *data){
    void **arg = (void **)data;
    auto dialogObject = (DialogDrop<cpDropResponse> *)arg[0];
    auto dialog = dialogObject->dialog();
    auto list = (GList *)arg[1];
    auto path = (char *)arg[2];
    int response;
    auto total = g_list_length(list);
    int bytes = 0;
    int totalBytes = 0;

    for (auto l=list; l && l->data; l=l->next){
      if (skip((char *)l->data, path)) continue;
      struct stat st;
      stat((char *)l->data, &st);
      totalBytes += st.st_size;
    }

    int k = 1;
    for (auto l=list; l && l->data; l=l->next, k++){
      if (skip((char *)l->data, path)) continue;

      struct stat st;
      stat((char *)l->data, &st);
      bytes += st.st_size;
      
      dialogObject->lockResponse();
      bool active = dialogObject->subClass()->active();
      if (!active) {
        dialogObject->unlockResponse();
        //THREADPOOL->clear();
        TRACE("Operation interrupted\n");
        break;
      }
      dialogObject->unlockResponse();
      // Currently active.
      //dialogObject->setProgress(k, total, path, (char *)l->data, bytes, totalBytes);
      TRACE("thread2 %s --> %s\n", (char *)l->data, path);
      // thread copy
      pathResponse::cpmv((char *)l->data, path, dialogObject->subClass()->copy());
      
      //sleep(1); // slow motion for debugging progress dialog.
      usleep(150);
    }

    for (auto l=list; l && l->data; l=l->next){ g_free(l->data);}
    g_list_free(list);
    g_free(path);
        
    TRACE("thread2 loop exit\n");
    return NULL;
  }

  static bool skip(const char *src, const char *tgt){
    if (strcmp(src, tgt)==0){
      TRACE("skipping %s\n", src);
      return true;
    }
    auto dir = g_path_get_dirname(src);
    if (strcmp(dir, tgt)==0){
      TRACE("skipping %s\n", src);
      g_free(dir);
      return true;
    }
    g_free(dir);
    return false;
  }
  
};

}
#endif
