use std::fmt;

/// Why a request was refused, in words for the person who asked: what is wrong and what to do.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct ForgeError(pub String);

impl ForgeError {
    pub fn new(message: impl Into<String>) -> Self {
        Self(message.into())
    }
}

impl fmt::Display for ForgeError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.write_str(&self.0)
    }
}

impl std::error::Error for ForgeError {}
