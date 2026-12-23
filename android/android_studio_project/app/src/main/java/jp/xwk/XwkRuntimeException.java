package jp.xwk;

/**
 * Base class for all unchecked exceptions thrown by the Xenia project components.
 */
public class XwkRuntimeException extends RuntimeException {
    public XwkRuntimeException() {
    }

    public XwkRuntimeException(final String name) {
        super(name);
    }

    public XwkRuntimeException(final String name, final Throwable cause) {
        super(name, cause);
    }

    public XwkRuntimeException(final Exception cause) {
        super(cause);
    }
}
