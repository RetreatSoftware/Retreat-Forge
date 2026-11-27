//! The project's `Cargo.lock`: the template's, without the left-out modules and under the
//! project's name, so the project builds with exactly the pinned engine and module commits
//! (`cargo build --locked`). Pure.

use crate::error::ForgeError;

const BLOCK: &str = "[[package]]\n";

/// The value of a block's `key = "value"` line.
fn value<'a>(block: &'a str, key: &str) -> Option<&'a str> {
    block
        .lines()
        .find_map(|line| line.strip_prefix(key)?.strip_prefix(" = \""))
        .and_then(|rest| rest.strip_suffix('"'))
}

/// Removes the packages `left_out`, renames the package `from` to `to`, and keeps Cargo's order.
pub fn rewrite_lock(
    lock: &str,
    left_out: &[&str],
    from: &str,
    to: &str,
) -> Result<String, ForgeError> {
    let lock = lock.replace("\r\n", "\n");
    let mut parts = lock.split(BLOCK);
    let header = parts.next().unwrap_or_default();
    let mut blocks = Vec::new();
    let mut renamed = false;
    for part in parts {
        let mut block = part.trim_end().to_string();
        let name = value(&block, "name")
            .ok_or_else(|| {
                ForgeError::new("the template's Cargo.lock has a package without a name")
            })?
            .to_string();
        if left_out.contains(&name.as_str()) {
            continue;
        }
        for gone in left_out {
            block = block.replace(&format!("\n \"{gone}\","), "");
        }
        if name == from {
            block = block.replacen(
                &format!("name = \"{from}\""),
                &format!("name = \"{to}\""),
                1,
            );
            renamed = true;
        } else if name == to {
            return Err(ForgeError::new(format!(
                "`{to}` is already the name of a package the game uses; give the game another name"
            )));
        }
        let name = value(&block, "name").unwrap_or_default().to_string();
        let version = value(&block, "version").unwrap_or_default().to_string();
        let source = value(&block, "source").unwrap_or_default().to_string();
        let version = semver::Version::parse(&version).map_err(|error| {
            ForgeError::new(format!(
                "the template's Cargo.lock: package `{name}`: {error}"
            ))
        })?;
        blocks.push(((name, version, source), block));
    }
    if !renamed {
        return Err(ForgeError::new(format!(
            "the template's Cargo.lock has no package `{from}`; run `cargo build` in the template"
        )));
    }
    blocks.sort_by(|(a, _), (b, _)| a.cmp(b));
    let body: Vec<String> = blocks
        .into_iter()
        .map(|(_, block)| format!("{BLOCK}{block}\n"))
        .collect();
    Ok(format!("{header}{}", body.join("\n")))
}
