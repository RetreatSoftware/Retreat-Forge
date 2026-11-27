//! The modules a template can build with, read at the commits it pins, and the check that a
//! selection of them fits together.

use crate::error::ForgeError;
use crate::selection::Selection;
use crate::template::Template;
use retreat_manifest::Manifest;
use retreat_resolver::resolve;
use semver::Version;
use serde::Deserialize;
use std::fs;
use std::process::Command;

/// What the pinned module repository offers.
#[derive(Debug, Clone)]
pub struct Catalog {
    pub manifests: Vec<Manifest>,
    /// The version of `retreat_engine_api` the template builds against.
    pub engine_api: Version,
}

#[derive(Deserialize)]
struct Metadata {
    packages: Vec<Package>,
}

#[derive(Deserialize)]
struct Package {
    name: String,
    version: Version,
    manifest_path: String,
}

/// Asks Cargo which sources the template's lock file pins (downloading them once if needed) and
/// reads every module's manifest there. Writes nothing into the template.
pub fn load_catalog(template: &Template) -> Result<Catalog, ForgeError> {
    let output = Command::new("cargo")
        .args([
            "metadata",
            "--format-version",
            "1",
            "--locked",
            "--manifest-path",
        ])
        .arg(template.folder.join("Cargo.toml"))
        .output()
        .map_err(|error| {
            ForgeError::new(format!(
                "cannot run `cargo` ({error}). Install Rust from https://rustup.rs and try again"
            ))
        })?;
    if !output.status.success() {
        return Err(ForgeError::new(format!(
            "Cargo could not read the template's dependencies (the first time needs a network \
             connection):\n{}",
            String::from_utf8_lossy(&output.stderr).trim()
        )));
    }
    let metadata: Metadata = serde_json::from_slice(&output.stdout)
        .map_err(|error| ForgeError::new(format!("cannot read what Cargo answered: {error}")))?;
    let mut manifests = Vec::new();
    let mut engine_api = None;
    for package in metadata.packages {
        if package.name == "retreat_engine_api" {
            engine_api = Some(package.version.clone());
        }
        if !package.name.starts_with("retreat_module_") {
            continue;
        }
        let text = fs::read_to_string(&package.manifest_path).map_err(|error| {
            ForgeError::new(format!("cannot read {}: {error}", package.manifest_path))
        })?;
        let manifest = Manifest::from_cargo_toml(&text).map_err(|problems| {
            let lines: Vec<String> = problems.iter().map(ToString::to_string).collect();
            ForgeError::new(lines.join("\n"))
        })?;
        manifests.push(manifest);
    }
    manifests.sort_by(|a, b| a.id.cmp(&b.id));
    let engine_api = engine_api.ok_or_else(|| {
        ForgeError::new("the template does not depend on retreat_engine_api: not a Retreat game")
    })?;
    Ok(Catalog {
        manifests,
        engine_api,
    })
}

/// Checks every module of the game `selection` makes (those every game of the template has, and
/// the chosen ones) with the module resolver.
pub fn check_modules(
    template: &Template,
    selection: &Selection,
    catalog: &Catalog,
) -> Result<(), ForgeError> {
    let dependencies = fs::read_to_string(template.folder.join("Cargo.toml")).map_err(|error| {
        ForgeError::new(format!("cannot read the template's Cargo.toml: {error}"))
    })?;
    let ids = game_modules(&template.spec, selection, &dependencies);
    resolve(&ids, &catalog.manifests, &catalog.engine_api)
        .map(|_| ())
        .map_err(|error| ForgeError::new(format!("these modules do not fit together:\n{error}")))
}

/// The ids of the modules in the game, in the order of the template's `Cargo.toml`.
pub(crate) fn game_modules(
    spec: &crate::template::TemplateSpec,
    selection: &Selection,
    cargo_toml: &str,
) -> Vec<String> {
    let optional = |id: &str| spec.optional_modules.iter().any(|module| module.id == id);
    let mut ids: Vec<String> = cargo_toml
        .lines()
        .filter_map(|line| line.strip_prefix("retreat_module_"))
        .filter_map(|rest| rest.split_whitespace().next())
        .filter(|id| !optional(id) || selection.has(id))
        .map(str::to_string)
        .collect();
    // A chosen module the template does not depend on is for the resolver to report.
    for id in &selection.modules {
        if !ids.contains(id) {
            ids.push(id.clone());
        }
    }
    ids
}
