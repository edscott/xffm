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
     }

  
};

}
#endif
