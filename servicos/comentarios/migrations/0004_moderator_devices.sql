-- Uma credencial por instalação. Tokens brutos ficam somente no cofre do operador.
CREATE TABLE moderator_devices (
 id TEXT PRIMARY KEY, label TEXT NOT NULL,
 token_hash TEXT NOT NULL UNIQUE CHECK(length(token_hash)=64),
 created_at INTEGER NOT NULL, revoked_at INTEGER
);

-- Configuração pública reconhecível em outra instalação, sem recuperar segredos.
CREATE TABLE comment_service_settings (key TEXT PRIMARY KEY, value TEXT NOT NULL);
