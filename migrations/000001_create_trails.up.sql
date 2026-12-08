CREATE OR REPLACE FUNCTION set_updated_at()
RETURNS TRIGGER AS $$
BEGIN
    NEW.updated_at = NOW();
    RETURN NEW;
END;
$$ LANGUAGE plpgsql;

-- One recorded route. There are no accounts: whoever creates a trail gets an edit token once,
-- and only its SHA-256 is kept here.
CREATE TABLE trails (
    id              UUID             PRIMARY KEY DEFAULT gen_random_uuid(),           -- public, used in /t/<id>
    edit_token_hash CHAR(64)         NOT NULL,
    name            VARCHAR(80)      NOT NULL CHECK (length(name) > 0),
    recorded_at     TIMESTAMPTZ      NOT NULL,                                       -- when the walk was recorded
    duration_s      INTEGER          NOT NULL DEFAULT 0 CHECK (duration_s >= 0),
    distance_m      DOUBLE PRECISION NOT NULL DEFAULT 0 CHECK (distance_m >= 0),     -- worked out by the server
    point_count     INTEGER          NOT NULL CHECK (point_count >= 2),
    -- The whole route in one value, [[lat, lng, time_ms, accuracy_m], ...]: it's always read and
    -- written whole, so one row per point would only add thousands of rows per trail.
    points          JSONB            NOT NULL CHECK (jsonb_typeof(points) = 'array'),
    created_at      TIMESTAMPTZ      NOT NULL DEFAULT NOW(),
    updated_at      TIMESTAMPTZ      NOT NULL DEFAULT NOW()
);

CREATE TRIGGER trails_set_updated_at
    BEFORE UPDATE ON trails
    FOR EACH ROW EXECUTE FUNCTION set_updated_at();
