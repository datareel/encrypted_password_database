// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team
// File Creation Date: 10/27/2026
// Date Last Modified: 10/27/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- // 
// ---------- Include File Description and Details  ---------- // 
// ----------------------------------------------------------- // 
/*
This library is free software; you can redistribute it and/or
modify it under the terms of the GNU Lesser General Public
License as published by the Free Software Foundation; either
version 3.0 of the License, or (at your option) any later version.

This library is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
General Public License for more details.

You should have received a copy of the GNU General Public
License along with this library; if not, write to the Free Software
Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  
USA

10/27/2026: Small dialogs, see misc_dlg.h
*/
// ----------------------------------------------------------- // 
#include "app_defs.h"
#include "fcfile.h" // 11/26/2026: FC_min_rsa_bits()

enum {
  ID_GENPW_GENERATE = 6401,
  ID_GENPW_COPY,
  ID_GENPW_USE
};

GeneratePasswordDialog::GeneratePasswordDialog(wxWindow *parent, PasswordEntry *t)
  : wxDialog(parent, wxID_ANY, "Generate Password", wxDefaultPosition, wxDefaultSize,
	     wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER)
{
  target = t;
  SetIcons(EPDBAppIcons());
  const int pad = FromDIP(10);
  wxBoxSizer *top = new wxBoxSizer(wxVERTICAL);
  wxFlexGridSizer *g = new wxFlexGridSizer(2, FromDIP(6), FromDIP(8));
  g->AddGrowableCol(1, 1);
  g->Add(new wxStaticText(this, wxID_ANY, "Length"), 0, wxALIGN_CENTER_VERTICAL);
  length = new wxSpinCtrl(this, wxID_ANY, "20", wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS, 8, 256, 20);
  g->Add(length, 0);
  g->AddSpacer(0);
  symbols = new wxCheckBox(this, wxID_ANY, "Use punctuation and symbols");
  g->Add(symbols, 0);
  g->Add(new wxStaticText(this, wxID_ANY, "Password"), 0, wxALIGN_CENTER_VERTICAL);
  result = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_READONLY);
  result->SetFont(EPDBMonoFont());
  result->SetMinSize(wxSize(FromDIP(320), -1));
  g->Add(result, 1, wxEXPAND);
  g->AddSpacer(0);
  strength = new PasswordStrength(this);
  g->Add(strength, 1, wxEXPAND);
  top->Add(g, 1, wxEXPAND | wxALL, pad);
  top->Add(EPDBNote(this, "Made with the program's cryptographic random number generator, every character "
		    "kind is used at least once.", 380), 0, wxLEFT | wxRIGHT, pad);

  wxBoxSizer *b = new wxBoxSizer(wxHORIZONTAL);
  wxButton *gen = new wxButton(this, ID_GENPW_GENERATE, "Generate");
  gen->SetBitmap(EPDBIcon("generate", EPDB_MENU_ICON_DIP));
  b->Add(gen, 0);
  wxButton *copy = new wxButton(this, ID_GENPW_COPY, "Copy");
  copy->SetBitmap(EPDBIcon("copy", EPDB_MENU_ICON_DIP));
  b->Add(copy, 0, wxLEFT, FromDIP(6));
  b->AddStretchSpacer();
  if(target) {
    wxButton *use = new wxButton(this, ID_GENPW_USE, "Use Password");
    use->SetDefault();
    b->Add(use, 0, wxLEFT, FromDIP(6));
  }
  b->Add(new wxButton(this, wxID_CANCEL, target ? "Cancel" : "Close"), 0, wxLEFT, FromDIP(6));
  top->Add(b, 0, wxEXPAND | wxALL, pad);
  SetEscapeId(wxID_CANCEL);
  SetSizerAndFit(top);
  SetMinSize(GetSize());

  Bind(wxEVT_BUTTON, &GeneratePasswordDialog::OnGenerate, this, ID_GENPW_GENERATE);
  Bind(wxEVT_BUTTON, &GeneratePasswordDialog::OnCopy, this, ID_GENPW_COPY);
  Bind(wxEVT_BUTTON, &GeneratePasswordDialog::OnUse, this, ID_GENPW_USE);
  length->Bind(wxEVT_SPINCTRL, [this](wxSpinEvent &) { Generate(); });
  symbols->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent &) { Generate(); });
  Generate();
  CentreOnParent();
}

GeneratePasswordDialog::~GeneratePasswordDialog()
{
  result->Clear();
}

void GeneratePasswordDialog::Generate()
{
  gxString pw;
  if(EPDBGeneratePassword((unsigned)length->GetValue(), symbols->GetValue() ? 1 : 0, pw) != 0) {
    result->ChangeValue("");
    ProgramError->Message("Cannot generate a password");
    return;
  }
  result->ChangeValue(wxString::FromUTF8(pw.c_str()));
  strength->Update(result->GetValue());
  SecureWipe(pw);
}

void GeneratePasswordDialog::OnGenerate(wxCommandEvent &WXUNUSED(event))
{
  Generate();
}

void GeneratePasswordDialog::OnCopy(wxCommandEvent &WXUNUSED(event))
{
  frame->CopyToClipboard(result->GetValue());
}

void GeneratePasswordDialog::OnUse(wxCommandEvent &WXUNUSED(event))
{
  if(target) target->SetValue(result->GetValue());
  result->Clear();
  EndModal(wxID_OK);
}

enum {
  ID_KEYGEN_BROWSE = 6421
};

static wxString KeyGenDefaultFile(int rsa)
// A file in the keys folder of the user folder that does not exist yet
{
  wxString dir = wxString::FromUTF8(progcfg->homeDir.c_str()) + wxFILE_SEP_PATH + "keys";
  if(!wxFileName::DirExists(dir)) wxFileName::Mkdir(dir, 0700, wxPATH_MKDIR_FULL);
  wxString user = wxGetUserId();
  if(user.IsEmpty()) user = "user";
  wxString base = rsa ? (user + "_rsa") : wxString("master");
  wxString ext = rsa ? ".pem" : ".key";
  wxString f = dir + wxFILE_SEP_PATH + base + ext;
  for(int i = 2; wxFileName::FileExists(f) || (rsa && wxFileName::FileExists(f + ".pub.pem")); i++) {
    f = dir + wxFILE_SEP_PATH + base + wxString::Format("_%d", i) + ext;
  }
  return f;
}

KeyGenDialog::KeyGenDialog(wxWindow *parent, int r)
  : wxDialog(parent, wxID_ANY, r ? "Generate RSA Key Pair" : "Generate Key File", wxDefaultPosition,
	     wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER)
{
  rsa = r;
  bits = 0;
  pass_input = confirm_input = 0;
  SetIcons(EPDBAppIcons());
  const int pad = FromDIP(10);
  wxBoxSizer *top = new wxBoxSizer(wxVERTICAL);
  wxFlexGridSizer *g = new wxFlexGridSizer(2, FromDIP(6), FromDIP(8));
  g->AddGrowableCol(1, 1);
  g->Add(new wxStaticText(this, wxID_ANY, rsa ? "Private key file" : "Key file"), 0, wxALIGN_CENTER_VERTICAL);
  wxBoxSizer *fs = new wxBoxSizer(wxHORIZONTAL);
  file_input = new wxTextCtrl(this, wxID_ANY, KeyGenDefaultFile(rsa));
  file_input->SetMinSize(wxSize(FromDIP(380), -1));
  fs->Add(file_input, 1, wxALIGN_CENTER_VERTICAL);
  fs->Add(new wxButton(this, ID_KEYGEN_BROWSE, "Browse..."), 0, wxLEFT, FromDIP(6));
  g->Add(fs, 1, wxEXPAND);
  if(rsa) {
    g->Add(new wxStaticText(this, wxID_ANY, "Key size"), 0, wxALIGN_CENTER_VERTICAL);
    wxArrayString sizes;
    unsigned min_bits = FC_min_rsa_bits();
    if(min_bits <= 2048) sizes.Add("2048 bits");
    sizes.Add("3072 bits (recommended)");
    sizes.Add("4096 bits");
    bits = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, sizes);
    bits->SetSelection(min_bits <= 2048 ? 1 : 0);
    g->Add(bits, 0);
    g->Add(new wxStaticText(this, wxID_ANY, "Passphrase"), 0, wxALIGN_CENTER_VERTICAL);
    pass_input = new PasswordEntry(this, wxID_ANY);
    g->Add(pass_input, 1, wxEXPAND);
    g->Add(new wxStaticText(this, wxID_ANY, "Confirm"), 0, wxALIGN_CENTER_VERTICAL);
    confirm_input = new PasswordEntry(this, wxID_ANY);
    g->Add(confirm_input, 1, wxEXPAND);
  }
  top->Add(g, 0, wxEXPAND | wxALL, pad);
  wxString note = rsa ?
    wxString("Writes the private key (PEM, encrypted with the passphrase, only you can read it) and the public "
	     "key, the same name with .pub.pem added. Give the public key to the database owner, who adds you "
	     "with Users, Add User. Keep the private key and the passphrase to yourself.") :
    wxString("Writes 128 random bytes that only you can read, for a database that opens with a key file "
	     "(New Database, Key file). Keep it on an encrypted volume or a separate device, and keep a backup: "
	     "without the key file the database cannot be opened.");
  top->Add(EPDBNote(this, note, 460), 0, wxLEFT | wxRIGHT, pad);
  message = new wxStaticText(this, wxID_ANY, "");
  message->SetForegroundColour(wxColour(192, 0, 0));
  top->Add(message, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, pad);
  wxBoxSizer *b = new wxBoxSizer(wxHORIZONTAL);
  b->AddStretchSpacer();
  wxButton *ok = new wxButton(this, wxID_OK, "Generate");
  ok->SetDefault();
  b->Add(ok, 0);
  b->Add(new wxButton(this, wxID_CANCEL, "Cancel"), 0, wxLEFT, FromDIP(6));
  top->Add(b, 0, wxEXPAND | wxALL, pad);
  SetEscapeId(wxID_CANCEL);
  SetSizerAndFit(top);
  SetMinSize(GetSize());
  Bind(wxEVT_BUTTON, &KeyGenDialog::OnBrowse, this, ID_KEYGEN_BROWSE);
  Bind(wxEVT_BUTTON, &KeyGenDialog::OnOK, this, wxID_OK);
  CentreOnParent();
}

KeyGenDialog::~KeyGenDialog()
{
  if(pass_input) pass_input->Clear();
  if(confirm_input) confirm_input->Clear();
}

void KeyGenDialog::OnBrowse(wxCommandEvent &WXUNUSED(event))
{
  wxFileName fn(EPDBExpandPath(file_input->GetValue()));
  wxFileDialog dialog(this, rsa ? "Save the private key as" : "Save the key file as", fn.GetPath(), fn.GetFullName(),
		      rsa ? "PEM files (*.pem)|*.pem|All files|*" : "Key files (*.key)|*.key|All files|*",
		      wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
  if(dialog.ShowModal() == wxID_OK) file_input->SetValue(dialog.GetPath());
}

void KeyGenDialog::OnOK(wxCommandEvent &WXUNUSED(event))
// Never overwrites a file: the generate functions refuse existing files
{
  message->SetLabel("");
  wxString f = EPDBExpandPath(file_input->GetValue());
  f.Trim().Trim(false);
  if(f.IsEmpty()) {
    message->SetLabel("Choose the file to write");
    return;
  }
  gxString fname((const char *)f.utf8_str());
  gxString err, pub_file;
  int ok = 0;
  wxBusyCursor busy;
  if(rsa) {
    wxString p = pass_input->GetValue();
    wxString c = confirm_input->GetValue();
    if(p.length() < AES_MIN_SECRET_LEN) {
      message->SetLabel(wxString::Format("The passphrase must be at least %d characters long", (int)AES_MIN_SECRET_LEN));
      return;
    }
    if(p != c) {
      message->SetLabel("The passphrases do not match");
      return;
    }
    wxString sel = bits->GetStringSelection();
    unsigned nbits = sel.StartsWith("4096") ? 4096 : (sel.StartsWith("2048") ? 2048 : 3072);
    MemoryBuffer pass;
    wxScopedCharBuffer u = p.utf8_str();
    pass.Cat(u.data(), (unsigned)u.length());
    ok = EPDBGenerateRSAKeyPair(fname.c_str(), nbits, pass, pub_file, err);
    pass.Clear(1);
    memset((void *)u.data(), 0, u.length());
  }
  else {
    ok = EPDBGenerateKeyFile(fname.c_str(), 0, err);
  }
  if(!ok) {
    ProgramError->Message(err.c_str());
    return;
  }
  gxString mbuf;
  if(rsa) {
    mbuf << clear << "Wrote the private key:\n" << fname << "\n\nand the public key:\n" << pub_file
	 << "\n\nGive the public key to the database owner. Keep the private key and its passphrase to yourself.";
  }
  else {
    mbuf << clear << "Wrote the key file:\n" << fname
	 << "\n\nKeep a backup of it in a safe place: without the key file the database cannot be opened.";
  }
  if(frame && frame->statusWin) *(frame->statusWin) << (rsa ? "Generated RSA key pair " : "Generated key file ")
						      << fname.c_str() << "\n";
  wxMessageBox(wxString::FromUTF8(mbuf.c_str()), GetTitle(), wxOK | wxCENTRE | wxICON_INFORMATION, this);
  EndModal(wxID_OK);
}

SelfDestructDialog::SelfDestructDialog(wxWindow *parent, int on, unsigned limit)
  : wxDialog(parent, wxID_ANY, "Self-Destruct Settings")
{
  SetIcons(EPDBAppIcons());
  const int pad = FromDIP(12);
  const int wrap = 420;
  wxBoxSizer *top = new wxBoxSizer(wxVERTICAL);
  wxBoxSizer *head = new wxBoxSizer(wxHORIZONTAL);
  head->Add(new wxStaticBitmap(this, wxID_ANY, EPDBIcon("security", 32)), 0, wxRIGHT, FromDIP(10));
  wxBoxSizer *texts = new wxBoxSizer(wxVERTICAL);
  texts->Add(EPDBHeading(this, "Destroy the records after too many failed opens"), 0, wxBOTTOM, FromDIP(6));
  wxStaticText *t = new wxStaticText(this, wxID_ANY,
				     "Self-destruct destroys every record of this database after the number of failed "
				     "opens below. It only counts guesses made through this program and epdb_auth_tool: "
				     "anyone with a copy of the file can guess offline or reset the counter.");
  t->Wrap(FromDIP(wrap));
  texts->Add(t, 0, wxBOTTOM, FromDIP(6));
  wxStaticText *w = new wxStaticText(this, wxID_ANY,
				     "A destroyed database cannot be recovered except from your own backups. "
				     "With self-destruct on, a read-only copy is not opened.");
  w->SetForegroundColour(EPDBWarningColour());
  w->Wrap(FromDIP(wrap));
  texts->Add(w, 0);
  head->Add(texts, 1);
  top->Add(head, 0, wxALL, pad);

  wxFlexGridSizer *g = new wxFlexGridSizer(2, FromDIP(6), FromDIP(8));
  enable = new wxCheckBox(this, wxID_ANY, "Self-destruct on");
  enable->SetValue(on != 0);
  g->Add(enable, 0, wxALIGN_CENTER_VERTICAL);
  g->AddSpacer(0);
  g->Add(new wxStaticText(this, wxID_ANY, "Failed opens allowed"), 0, wxALIGN_CENTER_VERTICAL);
  attempts = new wxSpinCtrl(this, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS,
			    1, FC_SD_MAX_ATTEMPTS, on ? (int)limit : FC_SD_DEFAULT_ATTEMPTS);
  g->Add(attempts, 0);
  top->Add(g, 0, wxLEFT | wxRIGHT, pad);
  attempts->Enable(on != 0);
  enable->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent &) { attempts->Enable(enable->GetValue()); });

  wxStdDialogButtonSizer *btns = new wxStdDialogButtonSizer();
  btns->AddButton(new wxButton(this, wxID_OK, "Save"));
  btns->AddButton(new wxButton(this, wxID_CANCEL));
  btns->Realize();
  top->Add(btns, 0, wxEXPAND | wxALL, pad);
  SetEscapeId(wxID_CANCEL);
  SetSizerAndFit(top);
  CentreOnParent();
}
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
