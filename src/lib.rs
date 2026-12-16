//! Jai support for Zed: registers the language server `jailsp` from Jacket.
//!
//! The server comes from `lsp.jailsp.binary.path` in Zed's settings, else `jailsp` on the
//! project's `PATH`. It runs as `jailsp --stdio`. The initialization options are the ones the
//! VS Code extension sends (`editors/vscode/src/extension.ts`, `serverSettings`), and the user's
//! `lsp.jailsp.initialization_options` and `lsp.jailsp.settings` are laid over them.
use zed_extension_api::{
    self as zed,
    serde_json::{self, Map, Value, json},
    settings::LspSettings,
    LanguageServerId, Result,
};

/// The name `[language_servers.jailsp]` gives the server in `extension.toml`.
const SERVER: &str = "jailsp";

struct JaiExtension;

/// The binary to run, or why there is none.
fn missing_server_message() -> String {
    "jailsp was not found. Install the Jacket toolchain so `jailsp` is on your PATH \
     (see https://jacket.matteopolak.com), or set `lsp.jailsp.binary.path` in your Zed settings \
     to the path of the jailsp binary."
        .to_string()
}

/// The options jailsp reads from `initializationOptions`, as the VS Code extension sends them
/// with every setting at its default. `trusted` is false: Zed gives an extension no word on
/// whether a worktree is trusted, so jailsp runs no `#run`, build metaprogram or computed
/// `#insert` until `lsp.jailsp.initialization_options.trusted` is set to true.
fn default_options() -> Value {
    json!({
        "completion": { "autoImport": true, "callSnippets": "addParentheses" },
        "inlayHints": { "closingBraceMinLines": 25 },
        "tests": { "codeLens": true },
        "codeLens": { "run": true },
        "indexing": "",
        "formatter": { "path": "" },
        "compileTime": {
            "evaluationBudget": 100_000_000,
            "checkTimeLimit": 0,
            "costLensSteps": 1_000_000,
            "limitNotices": true
        },
        "trusted": false,
        // This extension words no update notice itself, so jailsp does.
        "handlesUpdates": false,
        "programStatus": false
    })
}

/// Lays `over` on `base`: objects merge key by key, anything else replaces.
fn merge(base: &mut Value, over: Value) {
    match (base, over) {
        (Value::Object(base), Value::Object(over)) => {
            for (key, value) in over {
                match base.get_mut(&key) {
                    Some(slot) => merge(slot, value),
                    None => {
                        base.insert(key, value);
                    }
                }
            }
        }
        (base, over) => *base = over,
    }
}

fn options_with(user: Option<Value>) -> Value {
    let mut options = default_options();
    if let Some(user) = user {
        merge(&mut options, user);
    }
    options
}

impl zed::Extension for JaiExtension {
    fn new() -> Self {
        JaiExtension
    }

    fn language_server_command(
        &mut self,
        _language_server_id: &LanguageServerId,
        worktree: &zed::Worktree,
    ) -> Result<zed::Command> {
        let settings = LspSettings::for_worktree(SERVER, worktree).ok();
        let binary = settings.and_then(|settings| settings.binary);
        let configured = binary.as_ref().and_then(|binary| binary.path.clone());
        let command = match configured {
            Some(path) if !path.is_empty() => path,
            _ => worktree.which(SERVER).ok_or_else(missing_server_message)?,
        };
        let args = binary
            .as_ref()
            .and_then(|binary| binary.arguments.clone())
            .unwrap_or_else(|| vec!["--stdio".to_string()]);
        let env = binary
            .and_then(|binary| binary.env)
            .map(|env| env.into_iter().collect())
            .unwrap_or_else(|| worktree.shell_env());
        Ok(zed::Command { command, args, env })
    }

    fn language_server_initialization_options(
        &mut self,
        _language_server_id: &LanguageServerId,
        worktree: &zed::Worktree,
    ) -> Result<Option<Value>> {
        let user = LspSettings::for_worktree(SERVER, worktree)
            .ok()
            .and_then(|settings| settings.initialization_options);
        Ok(Some(options_with(user)))
    }

    // jailsp reads the `jai` section of `workspace/didChangeConfiguration`; it is the same shape as
    // the initialization options.
    fn language_server_workspace_configuration(
        &mut self,
        _language_server_id: &LanguageServerId,
        worktree: &zed::Worktree,
    ) -> Result<Option<Value>> {
        let settings = LspSettings::for_worktree(SERVER, worktree).ok();
        let mut section = options_with(
            settings
                .as_ref()
                .and_then(|settings| settings.initialization_options.clone()),
        );
        if let Some(user) = settings.and_then(|settings| settings.settings) {
            merge(&mut section, user);
        }
        let mut root = Map::new();
        root.insert("jai".to_string(), section);
        Ok(Some(serde_json::Value::Object(root)))
    }
}

zed::register_extension!(JaiExtension);

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn defaults_have_every_key_the_vscode_extension_sends() {
        let options = default_options();
        for key in [
            "completion", "inlayHints", "tests", "codeLens", "indexing", "formatter", "compileTime", "trusted",
        ] {
            assert!(options.get(key).is_some(), "missing {key}");
        }
        assert_eq!(options["completion"]["callSnippets"], "addParentheses");
        assert_eq!(options["inlayHints"]["closingBraceMinLines"], 25);
    }

    #[test]
    fn user_options_replace_single_keys() {
        let options = options_with(Some(json!({"completion": {"autoImport": false}, "trusted": true})));
        assert_eq!(options["completion"]["autoImport"], false);
        assert_eq!(options["completion"]["callSnippets"], "addParentheses");
        assert_eq!(options["trusted"], true);
    }

    #[test]
    fn missing_server_message_names_the_remedy() {
        let message = missing_server_message();
        assert!(message.contains("PATH") && message.contains("lsp.jailsp.binary.path"));
    }
}
